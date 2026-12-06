# mk3 kernel driver

Kernel driver for the Native Instruments Maschine MK3 (USB `17cc:1600`).
One module owns the whole device:

- **HID interface 4** (`hid_driver`): decodes report 0x01 into button/
  pad/knob/strip state and renders the LED reports 0x80/0x81.
  hidraw stays available (mk3disp feature reports keep working).
- **evdev** (`/dev/input/event*`, device name `Maschine MK3 Control
  Surface`): every control as a stable key/axis code, so desktop shortcuts
  can be bound to buttons.
- **sound card + ALSA sequencer client** `MK3-Linux` (card `mk3midi`,
  kernel client, six `MK3`-prefixed ports; named uniquely so it cannot
  collide with the snd-usb-audio card's "Maschine MK3" clients) plus a
  **rawmidi node** `/dev/snd/midiC<n>D0` named `MK3-Linux MIDI 1` — DAWs
  such as Bitwig
  enumerate MIDI via the rawmidi nodes, and surface events are mirrored
  into both the seq port and the rawmidi input:
  | Port       | Direction | Purpose                                  |
  |------------|-----------|------------------------------------------|
  | `MK3 Out`  | driver -> host | surface events (notes, CC, pressure); also mirrored to the rawmidi node |
  | `MK3 In`   | host -> driver | pad LED note feedback (seq); rawmidi output side parses note on/off the same way |
  | `MK3 EXT In`/`MK3 EXT Out` | DIN jacks | 5-pin MIDI on the back panel |
  | `MK3 Ctrl In`/`MK3 Ctrl Out` | Ctrl cable | host control protocol; Ctrl Out echoes host traffic to subscribers (GUI IC socket) |
- **USB interface 3** (`usb_driver`, taken from `snd-usb-audio`): the
  DIN/Ctrl USB-MIDI endpoints behind the `EXT`/`Ctrl` ports.
- **Config/LED state via sysfs**: mk3-gui pushes a binary config blob and
  the screensaver LED frames here; the module renders LEDs from it.

## Build

```sh
nix develop          # repo-root flake; gcc, make, kmod, pahole + KERNEL_DEV
make                 # mk3.ko against the flake's nixpkgs kernel
make load            # insmod ./mk3.ko
make unload          # rmmod mk3
```

`insmod` alone binds USB interface 3 when the udev rule has already
handed it over (at boot the rule does). Without the rule, the HID device
needs a one-time rebind from `hid-generic` so the mk3 hid driver takes it
over (find the name with `ls /sys/bus/hid/devices/`):

```sh
sudo insmod ./mk3.ko
echo -n 0003:17CC:1600.0017 | sudo tee /sys/bus/hid/drivers/hid-generic/unbind
echo -n 0003:17CC:1600.0017 | sudo tee /sys/bus/hid/drivers/mk3/bind
```

## Hot-swapping without a nixos-rebuild or reboot

To test a locally built `mk3.ko` (against the running kernel, see
`make KDIR=...` below) while the system still has the old build in its
module tree:

- the module pins itself while its sound card exists, so `rmmod`
  reports "in use" while the device is plugged: unplug the MK3 first
- `refcnt` drops to 0 only once no app holds the rawmidi node
  (`lsof /dev/snd/midiC*`) — quit the app if it stays at 1
- the udev rule auto-loads the *system* build on (re)plug, which races
  the `insmod`; the modprobe guard disables module auto-loading for the
  swap (restore it right after — nothing can load drivers meanwhile)
- when the module is loaded before the replug, the HID device and USB
  interface 3 bind to it automatically; no manual rebind is needed

```sh
# unplug the MK3
MP=$(cat /proc/sys/kernel/modprobe)                  # save the real modprobe path
echo /bin/false | sudo tee /proc/sys/kernel/modprobe  # disable module auto-loading
cat /sys/module/mk3/refcnt                           # wait for 0
sudo rmmod mk3 && sudo insmod ./mk3.ko
# replug the MK3
echo "$MP" | sudo tee /proc/sys/kernel/modprobe       # restore module auto-loading
cat /sys/module/mk3/srcversion                       # must match `modinfo ./mk3.ko`
```


At boot with the udev rule installed (see below) the module loads before
the HID device is bound, so no rebind is needed.

To build for the *running* kernel (required for insmod), point KDIR at its
build tree, e.g.:

```sh
make KDIR=/run/current-system/kernel-modules/lib/modules/$(uname -r)/build
```

(NixOS does not ship the running kernel's dev tree by default; build it
from the system kernel package or use `boot.extraModulePackages` below.)

## Install via NixOS module (recommended)

```nix
# flake input: mk3.url = "git+file:///home/sotem/repositories/sotem/maschine-mk3-linux";
services.maschine-mk3.enable = true;
```

This wires:

- `boot.extraModulePackages` — the module is rebuilt against the running
  system kernel (`cfg.package.override { kernel = ...; }`),
- `services.udev.packages` — `99-mk3-driver.rules` (see below).

The flake package alone builds against the flake's nixpkgs kernel:

```sh
nix build .                        # -> lib/modules/<kver>/updates/mk3.ko.xz
modinfo result/lib/modules/*/updates/mk3.ko.xz
```

## Module parameters

None. All configuration is pushed at runtime through sysfs (below) by
mk3-gui.

## udev rule (shipped in the package)

`99-mk3-driver.rules`:

- `TAG+="uaccess"` on the MK3 hidraw nodes (unprivileged feature reports).
- USB interface 3: `kmod load mk3` plus an explicit unbind from
  `snd-usb-audio` / bind to `mk3` take-over. This kernel has no
  `driver_override` attribute on usb interfaces, and the rule guards the
  take-over so the interface stays with `snd-usb-audio` when the mk3
  driver is not loaded. Note: the unbind fails while the MK3 USB audio
  card is held open (e.g. a running DAW), so replug the device with the
  DAW closed, or reload the module (`rmmod mk3 && modprobe mk3`);
  the card teardown is deferred (`snd_card_free_when_closed`), so
  unplugging never blocks.
- HID take-over: when `hid-generic` claimed the hid_device before the
  module was loaded, unbind it and bind the mk3 hid driver.
- The misc device's sysfs attributes are chmod'ed world-writable (sysfs
  creation masks world-write) so mk3-gui can push config and frames.
  `snd-usb-audio` keeps the audio interfaces 0-2; only the MK3 MIDI port
  it would create is intentionally dropped.

Manual fallback (rule absent), on each plug:

```sh
modprobe mk3
echo -n 3-3:1.3 > /sys/bus/usb/drivers/snd-usb-audio/unbind
echo -n 3-3:1.3 > /sys/bus/usb/drivers/mk3/bind
```

(Use the interface path from `ls /sys/bus/usb/devices/*:1.3`; on NixOS
kmod only reads the booted generation's module tree, so a reboot is
needed once after adding the module to `boot.extraModulePackages`.)

## sysfs interface — `/sys/class/misc/mk3/`

| Attribute    | Mode  | Format                                             |
|--------------|-------|----------------------------------------------------|
| `config`     | write | `struct mk3_cfg_blob` (`mk3_core/mk3_cfg.h`): magic `MK3C`, version, globals, 84 per-control entries incl. routing flags. Validated + atomically swapped, LEDs re-rendered |
| `led_state`  | read  | 103 bytes: report 0x80 (62) + report 0x81 (41) as currently rendered |
| `idle_ms`    | read  | ms since the last decoded input event (screensaver trigger) |
| `override`   | write | `1`/`0`: while held, `frame` bytes go to the hardware instead of the config-rendered state |
| `frame`      | write | 103 bytes (0x80 + 0x81), only while `override` is held |

Releasing (`override` 0) restores config-driven rendering.

## evdev key codes

Scheme (see the `evdev` column of `MK3_CONTROL_TABLE` in
`mk3_core/mk3_core.h`; names below from `linux/input-event-codes.h`):

- Transport/navigation use natural codes: `PLAY` = `KEY_PLAYPAUSE`,
  `STOP` = `KEY_STOPCD`, `RECORD` = `KEY_RECORD`, arrows =
  `KEY_LEFT`/`KEY_RIGHT`; the 4D encoder press = `BTN_STYLUS`, its
  rotation = `REL_HWHEEL`.
- Pads 1-16 = keypad codes (`KEY_KP1`..`KEY_KP9`, `KEY_KP0`,
  `KEY_KPMINUS`, `KEY_KPPLUS`, `KEY_KPDOT`, `KEY_KPENTER`,
  `KEY_KPASTERISK`, `KEY_KPSLASH`) matching the printed pad numbers.
- Knobs 1-8 = `ABS_X/Y/Z/RX/RY/RZ/THROTTLE/RUDDER` (absolute 0-999),
  touch strip = `ABS_WHEEL` (0-127).
- Group buttons A-H = `BTN_TRIGGER_HAPPY`-range joystick codes
  (`BTN_TL`, `BTN_TR`, `BTN_TL2`, `BTN_TR2`, `BTN_SELECT`, `BTN_START`,
  `BTN_MODE`, `BTN_THUMBL`); top rows and remaining buttons use
  `BTN_TRIGGER_HAPPY0`+n in table order.

### Button as desktop shortcut (MIDI suppressed)

Uncheck "MIDI output" for the control in mk3-gui (or clear the
`MK3_ROUTE_MIDI` flag in the config blob): the driver still emits the
evdev event, so bind it in the DE. For compositor-level remaps use hwdb:

```
# /etc/udev/hwdb.d/90-mk3.hwdb
evdev:input:b0003v17CCp1600*
 KEYBOARD_KEY_2c0=stopcd        # BTN_TRIGGER_HAPPY0 (CHANNEL row)
 KEYBOARD_KEY_0cf=playpause     # KEY_PLAYPAUSE (code 207)
```

Apply with `sudo systemd-hwdb update && sudo udevadm trigger` (rebind the
shortcut in the DE afterwards).

## Verification on hardware

With the device plugged in and the module loaded:

```sh
lsmod | grep mk3
cat /sys/class/misc/mk3/led_state | od -A d -t x1 | head   # 103 bytes of palette
evtest /dev/input/event*                            # PLAY press/release
aseqdump -p "MK3-Linux:MK3 Out"                   # pad strikes -> notes
aconnect -o                                        # client "Maschine MK3" (card mk3midi)
ls /dev/snd/midiC*                                 # ...D0 == "Maschine MK3 MIDI 1" (DAW port)
cat /dev/snd/midiC* 2>/dev/null | od -t x1         # same events, raw MIDI
```

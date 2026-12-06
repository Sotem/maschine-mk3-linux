# maschine-mk3

Open-source driver and configuration GUI for the Native Instruments
Maschine MK3 controller. Everything here was written from scratch
(reverse-engineered USB/HID protocol); no vendor code is included.

## Contents

```
├── mk3-driver/   Linux kernel module: HID control surface -> ALSA sequencer
│                 + rawmidi, DIN/Ctrl USB-MIDI, sysfs config/LED interface
├── mk3-gui/      GTK4 desktop app: control mapping, LED colors, screensaver,
│                 MIDI routing; talks to the driver via sysfs/ALSA seq
├── mk3_core/     Freestanding C core shared by the driver and the GUI
│                 (control table, palettes, velocity curves, LED rendering)
└── openspec/     Spec-driven development artifacts (specs, designs, tasks)
```

## Build

Everything builds from the repo-root flake:

```sh
nix develop     # gcc, make, kmod, pahole + KERNEL_DEV for the driver
```

Kernel driver:

```sh
cd mk3-driver
make            # produces mk3.ko
sudo make load  # or: sudo insmod ./mk3.ko
```

GUI (meson/ninja, gtkmm-4.0, alsa, jsoncpp):

```sh
cd mk3-gui
nix develop .. --command meson setup build
nix develop .. --command meson compile -C build
nix develop .. --command meson test -C build
```

See `mk3-driver/README.md` and `mk3-gui/README.md` for details.

## License

MIT — see [LICENSE](LICENSE).

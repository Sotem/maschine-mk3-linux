# mk3-gui

Maschine MK3 GTK4 config GUI: it configures the `mk3` kernel driver
(controls mapping, LED colors, screensaver, MIDI routing), shows the
live LED replica of the hardware, and streams screensaver frames to it.
Settings persist to `~/.config/mk3-gui/config.json`.

Hardware access (HID decode, LED reports, USB-MIDI DIN/Ctrl, ALSA
sequencer) lives in the kernel driver — see `../mk3-driver/README.md`.
The GUI talks to it through the driver's sysfs attributes
(`/sys/class/misc/mk3`) and subscribes its internal-control socket to
the driver's `MK3 Ctrl Out` seq port.

## Build dependencies

The project builds with meson/ninja and needs the following libraries,
found via pkg-config:

| Dependency | Provides | nixpkgs name |
|---|---|---|
| gtkmm-4.0 >= 4.10 | GUI toolkit | `gtkmm4` |
| alsa | ALSA sequencer MIDI | `alsa-lib` |
| jsoncpp | config.json read/write | `jsoncpp` |

Plus the build tools: a C++17 compiler (gcc/clang), `meson`, `ninja`,
`pkg-config`.

### Via nix (recommended, this is a NixOS machine)

Everything comes from the flake; no manual installs needed:

```sh
cd mk3-gui
nix develop .. --command meson setup build
nix develop .. --command meson compile -C build
nix develop .. --command meson test -C build
```

### Via system packages (Debian/Ubuntu-style)

```sh
sudo apt install build-essential pkg-config meson ninja-build \
    libgtkmm-4.0-dev libasound2-dev libjsoncpp-dev
cd mk3-gui
meson setup build
meson compile -C build
meson test -C build
```

Other distros: install the equivalents of the packages above
(e.g. `gtkmm4-devel`, `alsa-lib-devel`, `jsoncpp-devel` on Fedora).

## Run

```sh
./build/mk3-gui          # add -l/--log for the pad event logger
```

Requirements at runtime:

- the `mk3` kernel module must be loaded and probed (the GUI shows an
  error dialog if `/sys/class/misc/mk3` is missing),
- for pad LED feedback from a DAW, connect its MIDI track to the
  driver's `Maschine MK3:In` port,
- the IC socket (`/tmp/mk3_ic_events`) receives events the driver
  forwards on its `MK3 Ctrl Out` port.

Settings are loaded from `~/.config/mk3-gui/config.json` at startup and
written when the **Save** button in the window header is pressed; the
current state is pushed to the driver on every change.

# BLEShark Refresh

A CardputerZero app that walks you through flashing the starter firmware onto a BLEShark Nano.

1. Open **BLEShark Refresh** from the launcher.
2. Follow the picture: turn the Nano on, hold its LEFT button, plug it in, keep holding 2 more seconds.
3. The app runs `infishark flash setup` and shows its output. Answer the prompts with `Y` / `N` / `ENTER`.
4. When it finishes, unplug the Nano and use its own Settings > Update to get the latest firmware.

Keys: `ENTER` start / confirm, `ESC` back / exit, hold `ESC` to cancel a running flash.

The flasher output is also saved to `/tmp/bleshark-refresh.log`.

## infishark

The app looks for the `infishark` program in this order: bundled copy (`/usr/share/bleshark-refresh/bin/infishark`),
`~/.local/bin/infishark`, `/usr/local/bin`, `/usr/bin`, then `$PATH`.
To bundle it, add the aarch64 file as `vendor/infishark` in this repository before building.

## Build

Built from the CardputerZero Template (LVGL + CMake). See the Template README for the build presets.

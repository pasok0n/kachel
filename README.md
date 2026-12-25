# Kachel

Kachel (German for "tile") is a simple Qt 6 viewer for KDE Plasma that shows everything in `~/Pictures`,
including subfolders, as a masonry or justified wall. Newest files come first.

![Kachel showing a folder of photos as a masonry wall](docs/screenshot.webp)

- GIFs and animated WebPs play in the wall while they are on screen.
- Videos show a still frame. Click one to play or pause it in the wall, or
  double-click to open it large. Nothing plays until you press play.
- New files show up by themselves. If they are out of view, a message offers to
  take you there instead of moving the pictures you are looking at.
- Hidden files and folders are left out unless you tick "Hidden files" in the
  toolbar. Trash and thumbnail folders and `.cache` are always left out.
- The toolbar with layout, tile size and video volume slides in when the cursor
  reaches the top edge.
- If `~/Pictures` doesn't exist, the localized folder (such as `~/Bilder`) is used.

## Build on Linux

Needs Qt 6.6 or newer. Install the dependencies:

Arch, CachyOS, Manjaro:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative qt6-svg qt6-multimedia qt6-multimedia-ffmpeg qt6-imageformats kimageformats
```

Fedora:

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtmultimedia-devel qt6-qtsvg qt6-qtimageformats kf6-kimageformats
```

Debian 13 and recent Kubuntu:

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-declarative-dev qt6-multimedia-dev qt6-svg-plugins qt6-image-formats-plugins kimageformat6-plugins qml6-module-qtcore qml6-module-qtmultimedia qml6-module-qtquick-controls qml6-module-qtquick-layouts
```

Then build and install for your user, which also adds it to the application menu:

```bash
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

Don't copy a `build` folder from another machine; it has to be created fresh.

To show another folder: `kachel ~/Downloads`

## Build with Distrobox

Prefer not to install the build packages on your system? See
[Build with Distrobox](docs/distrobox.md).

## Keys

| Where  | Key                      | Action                              |
|--------|--------------------------|-------------------------------------|
| Wall   | Arrows, Page Up/Down, Home/End | Scroll                        |
| Wall   | F5                       | Check for changes now                |
| Wall   | Ctrl+H                   | Show or hide hidden files           |
| Viewer | Left / Right             | Previous / next                     |
| Viewer | Space                    | Play or pause a video, else next    |
| Viewer | Wheel, drag, double-click | Zoom and pan                       |
| Viewer | F or F11                 | Full screen (F11 also in the wall)  |
| Viewer | Esc                      | Back to the wall                    |

## Notes

- Supported image formats depend on the installed Qt plugins. `kimageformats`
  adds AVIF, HEIF, JPEG XL, RAW and others.
- Thumbnails are cached in `~/.cache/kachel` (up to 250 MB) and can be
  deleted any time.
- Tests: configure with `-DBUILD_TESTING=ON`, then run `ctest --test-dir build`.

## License

GPL-2.0-or-later, see [LICENSE](LICENSE).

# GoldenSquad

GoldenSquad is a C11 and raylib launcher interface. Select a build, enter a nickname and use Play to preview launch preparation locally. Settings adjusts the memory allocation for this session. Escape cancels settings or leaves the nickname field.

## Building

The build is driven by `fds.c`, which works on Linux (bundled x86-64 raylib, X11 + OpenGL) and Windows (bundled MinGW-w64 raylib). Bootstrap it once; afterwards it rebuilds itself whenever `fds.c` or `src/fds.h` changes.

```sh
clang -o fd fds.c          # Windows: clang -o fd.exe fds.c
./fd                       # dev build: -O0, debug info, ASan + UBSan with clang
./fd -build_type release   # optimized, stripped
./fd -run                  # build, then start build/goldensquad
```

Other flags: `-compiler gcc`, `-no_sanitaze`, `-force` (rebuild everything). Only changed sources are recompiled; touching any project header recompiles all of them. Run the launcher from the repository root so it finds `assets/`. Every run also writes `compile_commands.json`, which clangd and other editors use to find the include paths.

The layout and palette live in `src/theme.c`. Input and preparation state are updated in `src/update.c`, and rendering lives in `src/ui/`. The bundled Inter Regular and Bold fonts are from [Inter 3.19](https://github.com/rsms/inter/releases/tag/v3.19) and include their [license](assets/fonts/Inter-LICENSE.txt).

## Releasing an update

Installed launchers check [GitHub Releases](https://github.com/izymusicall-ctrl/GoldenSquad/releases) every time they start. When a newer version is published, the launcher shows an update window, then downloads the archive, unpacks it, replaces its files (executable and `assets/`, news included) and restarts into the new version.

To publish a version:

1. Put the new version in `VERSION`, for example `1.1.0`, and commit.
2. Push a matching tag:

   ```sh
   git tag v1.1.0
   git push origin v1.1.0
   ```

3. GitHub Actions (`.github/workflows/release.yml`) builds Linux and Windows, packs both with `./fd -package` and publishes the release. The release text on GitHub is shown in the update window under "What's new", and you can edit it there at any time.

The archives are named `goldensquad-linux-x86_64.tar.gz` and `goldensquad-windows-x86_64.tar.gz`. To install the launcher for the first time, unpack one into any folder you can write to and run `goldensquad` from there. A launcher started from `build/` in this repository never updates itself, because there is no `assets/` folder beside it.

To try an update without publishing one, point the launcher at a release description with `GOLDENSQUAD_UPDATE_URL`. It accepts the same JSON as `https://api.github.com/repos/izymusicall-ctrl/GoldenSquad/releases/latest`, and `file://` URLs work.

Building on Linux needs the libcurl headers, for example `sudo xbps-install libcurl-devel` on Void or `sudo apt install libcurl4-openssl-dev` on Debian and Ubuntu.

## Credits

- `assets/images/tech.png` is the ME Controller from [Applied Energistics 2](https://github.com/AppliedEnergistics/Applied-Energistics-2). Its textures are © Ridanisaurus Rid and AlgorithmX2 et al. and are licensed under [CC BY-NC-SA 3.0](https://creativecommons.org/licenses/by-nc-sa/3.0/). The icon is a rendered cube made from them, so it carries the same license.
- `assets/images/rpg.png` (the crossed swords) was drawn for this launcher.

## Writing news

Every news item is one text file in `assets/news/`. Add a file, restart the launcher, and it appears. The two newest files are shown on the main screen. Clicking one opens the reader with all news.

Name files so they sort by date, for example `2026-12-24-winter-event.txt`. The newest name is shown first. Save them as UTF-8, and write in Ukrainian or English, either works.

```text
title: Winter Event
category: Weekend event
date: 24.12.2026

The first paragraph. A long line wraps on its own.

# A subheading
- A bullet point
- Another bullet point

An empty line starts a new paragraph.
```

- `title:` is required. `category:` and `date:` are optional and are shown as written.
- The first empty line ends the header. Everything after it is the text.
- A line starting with `# ` is a subheading, a line starting with `- ` is a bullet. Other lines are shown as they are, with long ones wrapped.
- A file without a `title:` line is skipped, with a warning in the launcher's output.

## Settings

Nickname, memory, the selected build and the install folder are saved to `~/.config/goldensquad/settings.cfg` on Linux (`%APPDATA%\GoldenSquad\settings.cfg` on Windows). They are saved when you press Save in the settings and when the launcher closes. The install folder defaults to `~/.local/share/goldensquad` (`%APPDATA%\.goldensquad`). Browse opens the system folder dialog: zenity, kdialog or yad on Linux. Without one of those, click the path and type it.

## Artwork

The [canyon background](assets/images/canyon.png) was generated with the built-in ImageGen tool using this prompt.

> Use case: stylized-concept. Asset type: wide cinematic background for the GoldenSquad desktop launcher for a block-building game community. Create an original dark basalt voxel canyon at dusk with stacked terraced cliffs and a monumental stepped arch on the right leading to a warm amber light. Use detailed realistic stone material on blocky geometry, deep graphite shadows, burnt amber and muted antique gold rim lighting, and subdued atmospheric haze. Show the landscape from low eye level in a wide landscape framing, with the focal arch around 75% from the left and vertical center. The left 45% should be mostly near-black open mist and subtle stone silhouettes for live UI type on top. Compose to survive moderate center cropping on narrower monitors. Restrict the colors to charcoal, dark umber, and luminous amber. Create original forms and textures, with no existing game characters, branded textures, logos, in-image lettering, watermark, or UI.

# GoldenSquad

GoldenSquad is a C11 and raylib launcher interface. Select a build and press Play. Without a saved session the account window opens instead (and once at start): the Sign in tab takes a nickname and password, the Create account tab asks for the password twice. Its button only signs in or creates the account and closes the window; Play then starts the game. Tab moves between the fields, Enter signs in, Escape closes the window. The top bar shows the signed in nickname, with Sign in or Sign out beside it. Settings adjusts the memory allocation and the install folder.

## Building

The build is driven by `fds.c`, which works on Linux (bundled x86-64 raylib, X11 + OpenGL) and Windows (bundled MinGW-w64 raylib). Bootstrap it once; afterwards it rebuilds itself whenever `fds.c` or `src/fds.h` changes.

```sh
clang -o fd fds.c          # Windows: clang -o fd.exe fds.c
./fd                       # dev build: -O0, debug info, ASan + UBSan with clang
./fd -build_type release   # optimized, stripped
./fd -run                  # build, then start build/goldensquad
```

Other flags: `-compiler gcc`, `-no_sanitaze`, `-force` (rebuild everything). Only what changed is recompiled: the compiler writes the headers each source includes into `build/<name>.o.d`, so editing a header rebuilds just the sources that use it, and changing the compiler or a flag rebuilds everything once. The fonts, images and news the launcher loads are compiled into the executable (the `embedded_assets` list in `fds.c` generates `build/embedded_assets.c`, which pulls each file in with the assembler's `.incbin`), so `build/goldensquad` or `goldensquad.exe` runs on its own from any folder. A file in `assets/` on disk still wins over its built-in copy, so news and artwork can be edited without a rebuild when the launcher runs from the repository root. Every run also writes `compile_commands.json`, which clangd and other editors use to find the include paths.

The layout and palette live in `src/theme.c`. The launcher is two halves. The logic knows and decides and never draws or reads the mouse (it does not even include raylib): `src/app.c` (what a click or a key does, and what the background work reported), `src/account.c` (the account window and the saved session), `src/settings_window.c`, `src/play.c` (the Play button) and `src/status.c`, which works out every text the player is told. The interface in `src/ui/` shows that state: `input.c` turns the mouse and keyboard into calls on the logic, `animation.c` moves what moves, and `views.c` only draws. `src/main.c` joins the two, one frame at a time. Every HTTP request shares `src/net.c`. Paths and other long texts are built in the thread's temp arena from `fds.h` (`files_temp_path()` inside a `TEMP_SCOPE()`), not in buffers on the stack. The bundled Inter Regular and Bold fonts are from [Inter 3.19](https://github.com/rsms/inter/releases/tag/v3.19) and include their [license](assets/fonts/Inter-LICENSE.txt).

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

Nickname, memory, the selected build and the install folder are saved to `~/.config/GoldenSquad/settings.ini` on Linux (`%APPDATA%\GoldenSquad\settings.ini` on Windows). They are saved when you press Save in the settings and when the launcher closes. The install folder defaults to `~/.local/share/goldensquad` (`%APPDATA%\.goldensquad`). Changing the install folder moves what is already installed (Minecraft, Java and the builds) into the new one, so nothing is downloaded twice; the new folder must be on the same disk. Browse opens the system folder dialog: zenity, kdialog or yad on Linux. Without one of those, click the path and type it.

The password is never saved. After a successful sign-in the file keeps the session instead, in `[Account]`: the nickname, the server and a token that stands in for the password. While the nickname matches it, the top bar shows the nickname with a green light and Play needs no password; Sign out beside it ends the session on the server too and forgets it.

## Builds

The builds are listed in `src/globals.c`. A build with a `pack` URL can be installed: Play downloads it into `<install folder>/<build id>`, for example `~/.local/share/goldensquad/technomagic-rpg-1.21.1`. A build without one shows "This build is not available yet".

A pack is a `pack.json` that lists every file of the build with its size and SHA-1, plus the files themselves in `minecraft/` beside it. TechnoMagic RPG is published this way in [GoldenSquad-TMR](https://github.com/izymusicall-ctrl/GoldenSquad-TMR), whose README explains how to update it. Every Play checks the installed files and downloads only what is missing or changed:

- `mods` and `kubejs` always match the pack, and files the pack does not ship are deleted from them, so an update never leaves two versions of a mod.
- Other files, such as configs, are replaced only when the pack changes them. A player's own changes survive until then.
- Saves, `options.txt` and anything else the pack does not list are never touched.

Each download is checked against its SHA-1 before it replaces a file. The installed `pack.json` is kept in `.goldensquad/` inside the build folder.

### Starting the game

After the pack, Play installs what the game needs, once, shared by every build:

- `<install folder>/minecraft/`: Minecraft's own files (`versions`, `libraries`, `assets`), downloaded from Mojang and checked against their SHA-1.
- `<install folder>/runtime/`: the Java that Minecraft asks for (Java 21 for 1.21.1), from Mojang as well, so players need no Java of their own.
- NeoForge, at the version the pack names: the launcher downloads NeoForge's installer, checks it, and runs it once with that Java.

A build whose `pack.json` has an `"auth"` field, the base URL of the server's account API such as `"http://example.org:25566"`, only lets signed in players through. The account window reads that field from the selected build's `pack.json` and signs in with the password (`POST <auth>/api/login`; the Create account tab sends `"register": true`, and a taken nickname is reported as such), in the background (`src/signin.c`); a refusal stays in the window with the server's message. Play then checks the saved session (`POST <auth>/api/check`) after updating the pack; a session the server no longer accepts is forgotten and the account window opens again.

A build whose server has no fixed address says `"discover": 25566` in `pack.json` instead of `"auth"`. The launcher then finds the server on the local network, wherever it runs: it broadcasts `GOLDENSQUAD_DISCOVER 1` to UDP port 25566 on every network adapter (`src/lan.c`, `platform_lan_query()`), and the server's GSOptimizations mod answers from its own address with its game and API ports. Signing in and Play use `http://<that address>:25566`, and the address goes to the game as a `server=` line in `auth.txt`, where the main menu's "Join the server" picks it up. The server's computer must let in UDP and TCP 25566 and TCP 25565. The server's spelling of the nickname wins, so `izida` becomes `Izida` if that is the account. The session is handed to the game in `<build folder>/.goldensquad/auth.txt` (`name=` and `token=` lines, readable only by the player on Linux), which the server's mod reads to log the player in; builds without `"auth"` get no such file and start as before. `src/headers/auth.h` describes the API.

Then it starts the game in offline mode with the nickname and memory from the settings. The launcher window hides while the game runs and comes back when it closes; if the game exits with an error, the launcher says so with the exit code. The game's output goes to `<build folder>/logs/launcher-output.log`. The first Play downloads about 1.5 GB; later ones only check the files and start within seconds, and work without network once everything is installed.

## Artwork

The [canyon background](assets/images/canyon.png) was generated with the built-in ImageGen tool using this prompt.

> Use case: stylized-concept. Asset type: wide cinematic background for the GoldenSquad desktop launcher for a block-building game community. Create an original dark basalt voxel canyon at dusk with stacked terraced cliffs and a monumental stepped arch on the right leading to a warm amber light. Use detailed realistic stone material on blocky geometry, deep graphite shadows, burnt amber and muted antique gold rim lighting, and subdued atmospheric haze. Show the landscape from low eye level in a wide landscape framing, with the focal arch around 75% from the left and vertical center. The left 45% should be mostly near-black open mist and subtle stone silhouettes for live UI type on top. Compose to survive moderate center cropping on narrower monitors. Restrict the colors to charcoal, dark umber, and luminous amber. Create original forms and textures, with no existing game characters, branded textures, logos, in-image lettering, watermark, or UI.

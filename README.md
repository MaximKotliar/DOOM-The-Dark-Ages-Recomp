<p align="center"><img src="docs/logo.png" alt="DOOM: The Dark Ages" width="256"></p>

# DOOM The Dark Ages Recomp

**DOOM The Dark Ages Recomp** is a native Apple Silicon port of **DOOM: The Dark Ages** (id Software, 2025), made by
statically recompiling the original Windows release.

DOOM: The Dark Ages never had a Mac version. DOOM The Dark Ages Recomp translates the game's own 64-bit Windows
executable, function by function, into C and compiles it for arm64, so id Tech 8 runs natively on macOS, with no Wine,
no Rosetta and no x86 emulation at run time. The engine and game code run unchanged. The parts that talked to Windows
(windows and input, files, threads, audio, Steam) are replaced with native implementations. The renderer runs natively
on **Metal 4**, ray tracing included: id Tech 8's Vulkan backend is rewritten at its call sites, so no Vulkan runs at
all.

This is an unofficial community project. It is not affiliated with or endorsed by id Software, Bethesda or ZeniMax.
**You need your own copy of the game**: none of the game's code or data files are included in this repository.

<p align="center"><img src="docs/screenshot.jpg" alt="DOOM: The Dark Ages running natively on Apple Silicon" width="800"></p>

## Requirements

  - A Mac with an M3 or later. The game needs hardware ray tracing, which Apple silicon has from the M3 on; on an M1
    or M2 the installer and the game say so and stop. The port is developed on an M5 MacBook Air with 16 GB of memory.
  - macOS 26 or later.
  - [Xcode](https://apps.apple.com/app/xcode/id497799835) (free). The game's shaders are compiled with Xcode's Metal
    compiler. Open Xcode once after installing it. Its Metal Toolchain component (about 1 GB) is downloaded by the
    build when it is missing.
  - Your own copy of DOOM: The Dark Ages on Steam, at the supported build (below). Steam for Mac has to be running and
    signed in to the account that owns the game.

## Playing on macOS

  1. Install the **Windows** version of **DOOM: The Dark Ages** from Steam: with Steam for Mac and a compatibility
     tool (see Steam Play below), or with Steam for Windows in [CrossOver](https://www.codeweavers.com/crossover) or
     Whisky. Make sure the game is fully downloaded.
  2. Download `DOOM-The-Dark-Ages-Recomp-macOS.dmg` from the Releases page.
  3. Open it and run **Install DOOM The Dark Ages Recomp**. The installer finds your copy of the game, checks that
     it is the supported build, and builds the game on your Mac. It needs an internet connection, Apple's Command Line
     Tools (the installer offers to install them) and Xcode (the installer opens its App Store page when it is
     missing).
  4. Launch **DOOM The Dark Ages** from your Applications folder.

**Steam for Mac has to be running.** The port checks with Steam that your account owns the game, so the Steam for
Mac client has to be running and signed in to that account, both while the installer runs and every time you play.
This also applies when the game files themselves were downloaded with Steam for Windows in CrossOver or Whisky.

**The game opens by itself during installation.** Near the end of the build, a game window appears for about 30
seconds and then closes on its own. That is the installer starting the game once to collect its shaders, which are
then converted to Metal on your Mac. Leave it alone until it closes.

Note: release builds are not notarized by Apple, so macOS blocks the installer the first time it is opened. To allow
it, go to **System Settings > Privacy & Security** and click **Open Anyway**.

Some things worth knowing:
  - Settings are stored in `~/Library/Application Support/doom-the-dark-ages-recomp`, and your saves go to Steam Cloud
    as on Windows. The game data is read from your installation of the game, which is never modified.
  - The installer's **Hold game updates** option (on by default) keeps Steam from updating the game past the
    supported build. See below.
  - Controller rumble is off by default. With a controller connected, CoreHaptics' continuous player can keep a macOS
    service busy and cost the game more frame rate the longer it runs. Buttons and sticks still work. To turn rumble
    on, start the game with `RT_HAPTICS=on`, for example `open -a "DOOM The Dark Ages" --env RT_HAPTICS=on`.
  - On a display with HDR (EDR) the game turns on HDR mode by itself. In HDR mode with TAA as the anti-aliasing, some
    bright effects such as the super shotgun blast show black with red edges. This is the game's own behaviour, not
    the port's: in HDR mode the game raises those particles' saturation (to 10 for the blast), which makes their
    colour negative, and TAA cannot take negative colour. Use MetalFX upscaling, or turn HDR off in the game's display
    settings.
  - The installer contains no part of the game. The translated code and the Metal shaders are made on your Mac, from
    your copy.
  - To remove the port, run the installer again and choose **Uninstall DOOM The Dark Ages Recomp**. It releases the
    update hold it made. Your saved games and settings are kept.

### Supported game version

This port works with **Steam build 27066359** of DOOM The Dark Ages only (`DOOMTheDarkAges.exe` SHA-256
`80ae52b96b0060122a8b4ea402490b838e5b791c5d5d2f161d970556e3d86d6f`). Its patches are made for that build's code,
so a game update stops it until a version of the port for the new build is out.

#### Holding game updates

The installer and `scripts/build.sh` offer this; `scripts/updates.sh` does it any time (quit Steam first):

```
scripts/updates.sh status --online   # installed build, whether it is held, Valve's current build
scripts/updates.sh hold              # Steam leaves the game on build 27066359
scripts/updates.sh release           # undo: Steam updates the game as usual
```

`hold` makes Steam's record of the game (`steamapps/appmanifest_3017860.acf`) name Valve's current build and sets
"update only when I launch it", so Steam sees nothing to update and leaves the files alone. After each game update,
Steam shows the game as needing an update again: quit Steam and run `hold` again before pressing Play. Never use
"Verify integrity of game files" while held: Steam would download the new build. The idea comes from
[steam-update-freezer](https://github.com/mysteriousdev777/steam-update-freezer) by mysteriousdev777 (MIT,
`THIRD_PARTY_NOTICES`); unlike it, the manifest is not locked, because on a Mac a locked manifest let Steam start an
update and move the game's files out before failing (`tools/steam_updates.py`).

#### If Steam already updated the game

When Steam updates the game, the app says so when it starts and names the installed build. Its button copies the
commands that download build 27066359 for the parts that changed and opens the Steam console. To do it by hand:

1. Open the Steam console: paste `steam://open/console` into Safari's address bar (Steam must be running).
2. Paste the `download_depot` lines for the depots that changed (all of them, if unsure) and press Return:

   ```
   download_depot 3017860 3017862 1083603784370422740
   download_depot 3017860 3017863 4332716094921458322
   download_depot 3017860 3017864 1217094613139618369
   download_depot 3017860 3017865 6508691013012284956
   download_depot 3017860 3017866 51450828051076476
   download_depot 3017860 3017867 6429065869544062903
   download_depot 3017860 3017868 911072272546401739
   ```

   Depot 3017867 is about 98 GB and 3017864 about 13 GB; the others are small. Steam downloads a whole depot even when
   few of its files changed.
3. When each download completes, the console shows the folder it saved the files in. Copy their contents into the game
   folder (`steamapps/common/DOOMTheDarkAges`), replacing the files there.

Steam's own records still name the new build, and "Verify integrity of game files" puts the new build's files back.
These are all of the game's depots (Steam's public app info lists no language-specific ones).

### Steam Play (optional, needs NotProton)

Steam for Mac has the same compatibility-tool support as Steam on Linux, but it is switched off.
[NotProton](https://github.com/NotProtonNot/NotProton) switches it on. With NotProton installed, the installer's
**Steam Play: NSR** option (off by default) registers the game with **NightSight Recomp (NSR)**, the one Steam Play
tool all NightSightProductions ports share. Restart Steam, then choose it under **DOOM: The Dark Ages > Properties >
Compatibility > Force the use of a specific Steam Play compatibility tool > NightSight Recomp (NSR)**. Steam then
installs the Windows release in its Mac library, and Play on the game's own library entry starts DOOM The Dark Ages
Recomp. CrossOver or Whisky isn't needed in that setup.

Leave the game's Steam launch options empty: with a tool other than NotProton's own, Steam for Mac can't start a
launch that has them ("OS Error 260"). From a source build, `make steam-play` registers `build/DOOMTheDarkAges.app`.

## How It Works

DOOM The Dark Ages Recomp is built on [Recomp-Framework](https://github.com/NightSightProductions/Recomp-Framework),
NightSightProductions' static recompiler, included as the `framework/` submodule.

  - The framework's translator reads the executable and translates every function into C that runs against the
    original x86-64 register state, with guest memory mapped at the addresses the game expects. The game is compiled
    for AVX2, so the translator's AVX2 support is on (`RECOMP_AVX`).
  - The framework's runtime re-implements the Windows APIs the game imports: kernel32, user32 windows and messages on
    AppKit, files, input, audio on CoreAudio, and a Steam layer that bridges to the Steam for Mac client.
  - This repository holds what is specific to DOOM: The Dark Ages:
    - `src/render/`: the native Metal 4 renderer. id Tech 8's renderer backend is rewritten at the engine's own
      functions (`native.txt`, `patches.txt`), which call Metal directly. It is not a Vulkan-to-Metal translation
      layer: no Vulkan command stream is recorded and replayed, and there is no Vulkan loader or driver.
    - The game's SPIR-V shaders are collected from a first run of the game and converted to Metal at build time
      (`tools/shaders.py`, with SPIRV-Cross), then compiled into one Metal library with Xcode's Metal compiler. A
      shader the build did not see is converted when the game first asks for it.
    - Ray tracing: the acceleration structures are built with Metal, and the game's ray tracing shaders are rewritten
      into one Metal compute kernel using ray queries (`tools/rt_glue.py`, `src/render/rn_rt.m`), for everything the
      game ray traces: global illumination, shadows and reflections.
    - The engine builds its depth pyramids through samplers that return the minimum or maximum of the texels a
      linear filter would blend. On an M5 Metal's samplers do this; on an M4 (and, as far as is known, an M3) the
      setting is ignored and they average, which would make occlusion culling hide visible geometry. The renderer
      checks the GPU when it starts, and where the samplers average, the 30 shaders that use them
      (`tools/minmax_samplers.txt`) read and reduce the texels themselves, with the same results.
    - NRI and FidelityFX are replaced at their own interfaces, and MetalFX upscaling and frame generation stand in for
      DLSS. HDR output goes through EDR.

## Build Instructions

Building needs an Apple Silicon Mac with macOS 26, Xcode, Python 3 and
[SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) (the build installs it with Homebrew when it is missing).

  1. Clone the repository with its submodule:

     `git clone --recursive https://github.com/NightSightProductions/DOOM-The-Dark-Ages-Recomp.git`

  2. Build the game from your copy (Mac Steam's library is searched if no path is given):

     `scripts/build.sh "/path/to/steamapps/common/DOOMTheDarkAges"`

     This verifies the game files, translates the code to C, compiles it, starts the game once to collect its shaders
     (a window that closes by itself), converts them to Metal and creates `build/DOOMTheDarkAges.app`. It also offers
     the Steam Play tool and the update hold.

  3. Run it:

     `open build/DOOMTheDarkAges.app`

  4. To build the installer disk image, run:

     `setup/macos/build_installer.sh`

`SHADERS=msl` leaves the shaders as Metal source for macOS to compile instead of Xcode. It is for testing only: it ran
at about half the frame rate, and its ray tracing kernel did not finish compiling in minutes.

## License

The code in this repository is licensed under the terms of the **MIT License**. You can find the entire license in the
[LICENSE](LICENSE) file.

**DOOM: The Dark Ages**, its executable and data remain the property of their respective owners. The C code that the
build generates from the game's code (`gen/`) and the Metal shaders it converts from the game's shaders are derived
from the game and **must not be redistributed**; the repository is set up so that they are never committed.

The installer bundles a build of [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) (Apache License 2.0). The
update hold is adapted from [steam-update-freezer](https://github.com/mysteriousdev777/steam-update-freezer) by
mysteriousdev777 (MIT License, see `THIRD_PARTY_NOTICES`).

The DOOM: The Dark Ages logo and screenshots are shown only to identify the game; the logo is a trademark of its
respective owners.

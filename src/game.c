// DOOM The Dark Ages on Recomp-Framework's win64 target: the game's settings (see framework/win64/runtime/game.h). Every name
// the runtime needs for this game comes from here.
#include "game.h"

int rn_start_check(void);

const RtGame rt_game = {
    .name = "DOOM The Dark Ages",
    .start_check = rn_start_check,   // an M3 or later (hardware ray tracing), else a message (src/render/rn_device.m)
    .exe = "DOOMTheDarkAges.exe",                         // the Windows executable in the game folder
    .win_dir = "C:\\Games\\DOOMTheDarkAges",     // where the game believes it is installed (no trailing backslash)
    .data_name = "doom-the-dark-ages-recomp",                  // ~/Library/Application Support/doom-the-dark-ages-recomp: other drives, saves, settings
    .log_name = "DOOMTheDarkAges-recomp",        // ~/Library/Logs/DOOMTheDarkAges-recomp.log
    .env_prefix = "DOOMTHEDARKAGES",           // DOOMTHEDARKAGES_GAME_DIR, DOOMTHEDARKAGES_STEAM_OFFLINE, DOOMTHEDARKAGES_CLOUD ...
    .steam_folder = "DOOMTheDarkAges",       // steamapps/common/DOOMTheDarkAges, for finding the game
    .steam_app_id = 3017860,         // the game's Steam app ID (0: no Steam)
    .relaunch_prefix = "DOOMTheDarkAges",        // the game starting an exe named DOOMTheDarkAges* relaunches the app
    .computer_name = "MAC",
    // The exe is wrapped in SteamStub, whose loader needs Steam's Windows client: the app carries a copy that starts
    // at the game's own entry point (tools/steamstub.py, made at build time from the player's file) and loads it
    // instead. Its SHA-256 is that of the copy made from the supported release (scripts/build.sh checks the original).
    .image = "DOOMTheDarkAges.exe",
    .exe_sha256 = "1261c06ec49f2b1c045f9fe330c4dc96ddd1cf25dc55db21b9120bc728836ea0",
    // The supported release: Steam build 27066359. The game folder's DOOMTheDarkAges.exe (SteamStub-wrapped) must be
    // that build's, or the app stops before it loads anything and names the installed build; its button copies the
    // Steam console commands that download build 27066359 for the depots that changed (scripts/build.sh checks the
    // same file). A Steam update changes the game's code, and this port's patches only fit the build they were made
    // for. Manifests from steamapps/appmanifest_3017860.acf of that build; Steam's public app info (api.steamcmd.net)
    // lists the same seven depots, none of them language-specific.
    .source_sha256 = "80ae52b96b0060122a8b4ea402490b838e5b791c5d5d2f161d970556e3d86d6f",
    .steam_build = "27066359",
    .steam_depots = (const RtSteamDepot[]){
        { 3017862, "1083603784370422740", 460417427 },
        { 3017863, "4332716094921458322", 399 },
        { 3017864, "1217094613139618369", 12977103650 },
        { 3017865, "6508691013012284956", 0 },
        { 3017866, "51450828051076476", 232 },
        { 3017867, "6429065869544062903", 98005826083 },
        { 3017868, "911072272546401739", 79855342 },
        { 0 },
    },
    .steam_update_help = "Afterwards, to keep Steam from updating the game again: quit Steam and run "
                         "scripts/updates.sh hold in the folder you built the app from (README.md, \"Holding game "
                         "updates\").",
    // what SteamStub checked: the game only starts with Steam for Mac running and signed in to an account that owns it
    .steam_require_ownership = 1,
    // the game saves (campaign slots GAME-AUTOSAVE<n>, the profile with its settings) through ISteamRemoteStorage, the
    // same files the Windows release keeps: forwarded to the Steam client, so the Mac continues the Windows saves
    .steam_remote_storage = 1,
    // the exe is compiled for AVX2 and translated with it (RECOMP_AVX in the Makefile): CPUID reports it
    .cpu_avx2 = 1,
    // id Tech hides the cursor and re-centers it every frame
    .virtual_cursor = 1,
};

// Controller rumble is off by default: with a controller connected, the framework's CoreHaptics player can send
// gamecontrollerd into a busy loop that costs the game more frame rate the longer it runs (Recomp-Framework PR #16:
// 70 -> under 20 fps on an M4 Max). Pad input is unaffected. RT_HAPTICS=on (any value but "off") turns rumble back on.
#include <stdlib.h>
__attribute__((constructor)) static void haptics_default_off(void) { setenv("RT_HAPTICS", "off", 0); }

// RT_RN_COMPILE_SHADERS=1 (scripts/build.sh and the installer): macOS compiles the ray tracing kernel (and a
// SHADERS=msl build's Metal source shaders) and the app quits, before the game loads anything. macOS keeps what it
// compiled for this app location (about a minute on an M5 the first time), so the first game start does not wait.
#include <unistd.h>
__attribute__((constructor)) static void compile_shaders_only(void) {
    if (!getenv("RT_RN_COMPILE_SHADERS")) return;
    extern int rn_compile_shaders(void);
    _exit(rn_compile_shaders());
}

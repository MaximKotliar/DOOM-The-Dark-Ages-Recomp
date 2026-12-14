// Steam Cloud saves (rt_game.steam_remote_storage): RT_SAVE_LOG=1 logs each save file call the game makes through
// ISteamRemoteStorage (what it does and the file's name) and lets it through unchanged.
#include <stdlib.h>
#include "game.h"
#include "rt.h"

const char *rt_steam_storage_name(int op, const char *name, char *buf, size_t n) {
    (void)buf;
    (void)n;
    static int on = -1;
    if (on < 0) { const char *e = getenv("RT_SAVE_LOG"); on = e && *e == '1'; }
    if (on) {
        static const char *const ops[] = { "read", "write", "delete", "share", "stream", "setting", "list" };
        rt_log("[save] %s %s\n", op >= 0 && op <= RT_RS_LIST ? ops[op] : "?", name);
    }
    return name;
}

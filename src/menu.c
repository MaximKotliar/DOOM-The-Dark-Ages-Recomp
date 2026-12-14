// The video settings menu, for what this port runs: NVIDIA DLSS Super Resolution is MetalFX's upscaler here and DLSS
// Frame Generation MetalFX's frame interpolator (the game's Streamline calls are answered by
// src/render/rn_streamline.m), and FSR, XeSS and DLSS Ray Reconstruction have nothing behind them on a Mac (AMD's and
// Intel's libraries are Windows DLLs: FSR stops the game at its first texture).
//
// - Names: the menu's texts read DLSS's names as MetalFX's. Every text the game shows comes from a string decl through
//   0x140491c00 (decl, out, language, sentence index), which stores the text's interned string in *out; a patch at its
//   exit (patches.txt) calls menu_text, which replaces it by the decl's name or by the text itself.
// - Choices: the upscaler list leaves out FSR and XeSS (a patch in its option filter, 0x141f796b0), DLSS (MetalFX) is
//   offered on this machine (ui_settings_dummy_dlss_enabled, the game's own switch for that), and r_antialiasing is
//   never left at FSR (3) or XeSS (4), from an older profile say: MetalFX (2) instead.
// - Present From Compute (r_presentFromAsync) is held at 0 and greyed out (on the in-game settings page, patches.txt;
//   on the main menu's page, built from data, by its row's and its toggle's enabled checks: "conditions" below): every engine
//   queue is one Metal queue here, so it changes nothing.
// - NVIDIA Reflex is greyed out ("conditions" below): it does nothing on a Mac.
//
// RT_UI_TEXT_LOG=1 logs each video settings text, and each text that names an upscaler, frame generation or a
// denoiser, the first time it is shown, with its decl's name and the game's own text.
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <os/lock.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "rt.h"

// ---- names ----
typedef struct { const char *match, *text; uint64_t interned; } Text;
static Text by_name[] = {   // the decl's name after ".../settings/video/"
    { "render_upscaler_option_dlss", "MetalFX" },
    { "upscaler_dlss", "MetalFX" },
    { "dlss_superresolution_title", "MetalFX Upscaling" },
    { "dlss_title", "MetalFX Upscaling" },
    { "dlss_mode_option_dlaa", "Native AA" },
    { "dlss_mode_dlaa", "Native AA" },
};
static Text by_text[] = {   // the game's own (English) text
    { "DLSS", "MetalFX" },
    { "NVIDIA DLSS", "MetalFX" },
    { "Nvidia DLSS", "MetalFX" },
    { "DLSS Mode", "MetalFX Upscaling" },
    { "DLSS Super Resolution", "MetalFX Upscaling" },
    { "NVIDIA DLSS Super Resolution", "MetalFX Upscaling" },
    { "DLAA", "Native AA" },
    { "DLSS Frame Generation", "MetalFX Frame Generation" },
    { "NVIDIA DLSS Frame Generation", "MetalFX Frame Generation" },
    { "DLSS FG", "MetalFX Frame Generation" },
};

static uint64_t interned(CPU *c, Text *t) {   // the engine's interned copy of t->text (idAtomicString = text), made once
    uint64_t v = __atomic_load_n(&t->interned, __ATOMIC_ACQUIRE);
    if (v) return v;
    const uint64_t args[2] = { (uint64_t)(uintptr_t)&v, (uint64_t)(uintptr_t)t->text };
    guest_call(c, 0x1421bed20ull, 2, args);
    __atomic_store_n(&t->interned, v, __ATOMIC_RELEASE);
    return v;
}

static const char *decl_name(uint64_t decl, char *buf, size_t size) {   // without a "$platform" suffix
    const char *n = (const char *)PTR(*(uint64_t *)PTR(decl + 8));
    if (!n) return NULL;
    size_t len = strcspn(n, "$");
    if (len >= size) return NULL;
    memcpy(buf, n, len);
    buf[len] = 0;
    return buf;
}

static void log_once(const char *name, const char *text) {
    static int on = -1;
    if (on < 0) { const char *e = getenv("RT_UI_TEXT_LOG"); on = e && *e == '1'; }
    if (!on) return;
    static const char *words[] = { "DLSS", "DLAA", "XeSS", "NVIDIA", "Intel", "FSR", "AMD", "Reflex", "Frame Gen",
                                   "Ray Recon", "Denois", "Upscal" };
    bool hit = strstr(name, "settings/video/") != NULL;
    for (size_t i = 0; !hit && text && i < sizeof words / sizeof *words; i++) hit = strcasestr(text, words[i]) != NULL;
    if (!hit) return;
    static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
    static char *seen[2048];
    static int nseen;
    os_unfair_lock_lock(&lock);
    for (int i = 0; i < nseen; i++)
        if (!strcmp(seen[i], name)) { os_unfair_lock_unlock(&lock); return; }
    if (nseen < 2048) seen[nseen++] = strdup(name);
    os_unfair_lock_unlock(&lock);
    rt_log("[menu] %s: %s\n", name, text ? text : "(none)");
}

// Titles do not come through menu_text: the menu reads them from their string decls by another way. So the decls that
// name DLSS have their English text replaced where it is kept, once, when the first video settings text is shown (the
// decls are loaded by then). A string decl: +0x120 localized (byte), +0x98 one entry per language (24 bytes: the
// sentences, their count at +8; one entry when not localized), +0xa0 the entry count. Sentences are interned strings.
enum { G_STRING_DECLS = 0x1477419c0, G_DECL_FIND = 0x140cff500 };   // the string decl collection; (type, name, 0, 0)
static const char *const renamed_decls[] = {
    "ui/settings/video/dlss_frame_gen_title",       "ui/settings/video/dlss_superresolution_title",
    "ui/settings/video/dlss_mode_option_dlaa",      "ui/settings/video/render_upscaler_option_dlss",
    "ghost/ui/settings/video/dlss_title",           "ghost/ui/settings/video/dlss_fg_title",
    "ghost/ui/settings/video/dlss_mode_dlaa",       "ghost/ui/settings/video/upscaler_dlss",
};
static void rename_decls(CPU *c) {
    for (size_t k = 0; k < sizeof renamed_decls / sizeof *renamed_decls; k++) {
        const uint64_t args[4] = { *(uint64_t *)PTR(G_STRING_DECLS + 8), (uint64_t)(uintptr_t)renamed_decls[k], 0, 0 };
        uint64_t decl = guest_call(c, G_DECL_FIND, 4, args);
        if (!decl) { rt_log("[menu] no string decl %s\n", renamed_decls[k]); continue; }
        uint64_t entries = *(uint64_t *)PTR(decl + 0x98);
        int count = *(uint8_t *)PTR(decl + 0x120) ? *(int32_t *)PTR(decl + 0xa0) : 1;
        if (!entries || count < 1 || count > 64) { rt_log("[menu] %s: %d languages?\n", renamed_decls[k], count); continue; }
        int replaced = 0;
        for (int i = 0; i < count; i++) {
            uint64_t sentences = *(uint64_t *)PTR(entries + 24 * (uint64_t)i);
            int n = *(int32_t *)PTR(entries + 24 * (uint64_t)i + 8);
            for (int j = 0; sentences && j < n && j < 16; j++) {
                uint64_t *slot = (uint64_t *)PTR(sentences + 8 * (uint64_t)j);
                const char *text = *slot ? (const char *)PTR(*slot) : NULL;
                for (size_t m = 0; text && m < sizeof by_text / sizeof *by_text; m++)
                    if (!strcmp(text, by_text[m].match)) { *slot = interned(c, &by_text[m]); replaced++; break; }
            }
        }
        rt_log("[menu] %s: %d English text%s renamed (%d languages)\n", renamed_decls[k], replaced, replaced == 1 ? "" : "s", count);
    }
}

// Every string the engine interns comes through 0x1421bea10 (table, text, ...): patches.txt calls this at its entry
// with the text, and the text to intern instead is returned. The menu's English descriptions that name DLSS (string
// decls loaded from data, logged by RT_UI_TEXT_LOG=1) are replaced whole, by exact match: a word swap would also hit
// identifiers (r_streamlineDLSSGMode) and other languages' grammar. Other languages keep NVIDIA's names.
static const struct { const char *match, *text; } descriptions[] = {
    { "Selects which Upscaler to use. Choose from idTech8 TAA, NVIDIA DLSS, AMD FSR, or Intel XeSS. Rendering upscalers "
      "like DLSS, FSR, and XeSS are technologies designed to improve gaming performance and visual quality by rendering "
      "images at a lower resolution and then upscaling them to a higher resolution. Please note that DLSS requires a "
      "NVIDIA GPU.",
      "Selects which Upscaler to use. Choose from idTech8 TAA or MetalFX. MetalFX Upscaling improves performance by "
      "rendering images at a lower resolution and then upscaling them to a higher resolution with Apple's MetalFX." },
    { "NVIDIA DLSS uses AI to boost frame rates while maintaining great image quality and responsiveness. This feature "
      "requires a GeForce RTX graphics card.",
      "MetalFX boosts frame rates while maintaining great image quality and responsiveness, using Apple's MetalFX on "
      "the Mac's GPU." },
    { "Deep Learning Super Sampling (DLSS) is a technology which uses a deeplearning neural network to boost frame rates.",
      "MetalFX Upscaling renders the game at a lower resolution and reconstructs a sharp image at the output "
      "resolution, to boost frame rates." },
    { "Frame Generation boosts frame rates by using AI to render additional frames. 2X is supported on a GeForce RTX 40 "
      "Series graphics card or higher while 3x and 4x are supported on a GeForce RTX 50 Series graphics card.",
      "MetalFX Frame Generation boosts frame rates by creating an additional frame between each pair of rendered "
      "frames, using Apple's MetalFX on the Mac's GPU." },
    { "Frame Generation boosts frame rates by using AI to render additional frames. 2X is supported on a GeForce RTX 40 "
      "Series graphics card or higher, while 3x and 4x are supported on a GeForce RTX 50 Series graphics card.",
      "MetalFX Frame Generation boosts frame rates by creating an additional frame between each pair of rendered "
      "frames, using Apple's MetalFX on the Mac's GPU." },
    { "Toggles Vertical Sync for DLSS Frame Generation.", "Toggles Vertical Sync for MetalFX Frame Generation." },
    { "DLSS Frame Generation VSync", "MetalFX Frame Generation VSync" },
};
static bool text_log_on(void) {
    static int on = -1;
    if (on < 0) { const char *e = getenv("RT_UI_TEXT_LOG"); on = e && *e == '1'; }
    return on;
}
uint64_t menu_intern(uint64_t text) {
    if (!text) return text;
    const char *s = (const char *)PTR(text);
    if (s[0] != 'S' && s[0] != 'N' && s[0] != 'D' && s[0] != 'T' && s[0] != 'F' && !text_log_on()) return text;   // (each match's start)
    if (!strchr(s, ' ')) return text;   // identifiers and names: no spaces
    for (size_t i = 0; i < sizeof descriptions / sizeof *descriptions; i++)
        if (!strcmp(s, descriptions[i].match)) return (uint64_t)(uintptr_t)descriptions[i].text;
    if (!text_log_on()) return text;
    // RT_UI_TEXT_LOG=1: each sentence naming NVIDIA's features, once
    if (!strstr(s, "DLSS") && !strstr(s, "NVIDIA") && !strstr(s, "Nvidia") && !strstr(s, "DLAA") && !strstr(s, "Reflex") &&
        !strstr(s, "GeForce") && !strstr(s, "Radeon"))
        return text;
    static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
    static uint32_t seen[512];
    static int nseen;
    uint32_t h = 2166136261u;
    for (const char *p = s; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    os_unfair_lock_lock(&lock);
    for (int i = 0; i < nseen; i++)
        if (seen[i] == h) { os_unfair_lock_unlock(&lock); return text; }
    if (nseen < 512) seen[nseen++] = h;
    os_unfair_lock_unlock(&lock);
    rt_log("[menu] text: %s\n", s);
    return text;
}

void menu_text(CPU *c, uint64_t decl, uint64_t out) {
    char buf[256];
    const char *name = decl_name(decl, buf, sizeof buf);
    if (!name) return;
    const char *text = (const char *)PTR(*(uint64_t *)PTR(out));
    log_once(name, text);
    Text *t = NULL;
    const char *video = strstr(name, "settings/video/");
    static atomic_int renamed;
    if (video && !atomic_exchange(&renamed, 1)) rename_decls(c);
    if (video) {
        video += strlen("settings/video/");
        for (size_t i = 0; !t && i < sizeof by_name / sizeof *by_name; i++)
            if (!strcmp(video, by_name[i].match)) t = &by_name[i];
    }
    for (size_t i = 0; !t && text && i < sizeof by_text / sizeof *by_text; i++)
        if (!strcmp(text, by_text[i].match)) t = &by_text[i];
    if (t) *(uint64_t *)PTR(out) = interned(c, t);
}

// ---- choices ----
enum {
    G_SETTINGS    = 0x14a9707d0,   // the settings system (as in src/render/rn_console.c)
    G_SETTING_SET = 0x14214d5a0,   // (setting, value string, force)
    VT_FIND       = 0x20,          // (system, name) -> setting or 0
};
static uint64_t setting_aa, setting_dlss_offered, setting_async_present;
// "Present From Compute" (patches.txt 141c5b9f2, 141c1feb0): the video page's new item is greyed out as the game's own
// page update does it (F_141c56690: state 5, then a refresh through its vtable +0x38), and held there: the state is
// set again once the item has its widget.
static _Atomic uint64_t async_present_item;
void menu_async_present_off(CPU *c, uint64_t item) {
    if (!item) return;
    async_present_item = item;
    const uint64_t state[2] = { item, 5 };
    guest_call(c, 0x141c1feb0ull, 2, state);
    const uint64_t self[1] = { item };
    guest_call(c, *(uint64_t *)PTR(*(uint64_t *)PTR(item) + 0x38), 1, self);
    static atomic_int logged;
    if (!atomic_exchange(&logged, 1)) rt_log("[menu] Present From Compute: greyed out (item %llx)\n", (unsigned long long)item);
}
// RT_UI_TEXT_LOG=1: each menu item whose state is set, once per item and state, with its vtable and title decl's name
// (item +0x198 in the video page's items: read with checks, as other items may keep something else there)
static bool safe_read(uint64_t at, void *out, size_t n) {
    mach_vm_size_t got = 0;
    return mach_vm_read_overwrite(mach_task_self(), (mach_vm_address_t)at, n, (mach_vm_address_t)(uintptr_t)out, &got) == KERN_SUCCESS && got == n;
}
static void log_item_state(uint64_t item, uint32_t state) {
    static int on = -1;
    if (on < 0) { const char *e = getenv("RT_UI_TEXT_LOG"); on = e && *e == '1'; }
    if (!on) return;
    static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
    static uint64_t seen[1024];
    static int nseen;
    uint64_t key = item ^ ((uint64_t)state << 56);
    os_unfair_lock_lock(&lock);
    for (int i = 0; i < nseen; i++)
        if (seen[i] == key) { os_unfair_lock_unlock(&lock); return; }
    bool fresh = nseen < 1024;
    if (fresh) seen[nseen++] = key;
    os_unfair_lock_unlock(&lock);
    if (!fresh) return;
    uint64_t vt = 0, decl = 0, name = 0;
    char text[128] = "?";
    safe_read(item, &vt, 8);
    if (safe_read(item + 0x198, &decl, 8) && decl && safe_read(decl + 8, &name, 8) && name && safe_read(name, text, sizeof text - 1))
        text[sizeof text - 1] = 0;
    else
        strcpy(text, "?");
    rt_log("[menu] item %llx (vtable %llx) state %u: %s\n", (unsigned long long)item, (unsigned long long)vt, state,
           strspn(text, "abcdefghijklmnopqrstuvwxyz0123456789_/$") == strlen(text) ? text : "?");
}
uint64_t menu_item_state(uint64_t item, uint64_t state) {
    log_item_state(item, (uint32_t)state);
    if (item != async_present_item || (uint32_t)state == 5) return state;
    static atomic_int logged;
    if (atomic_fetch_add(&logged, 1) < 5)
        rt_log("[menu] Present From Compute: state %u held at 5 (disabled)\n", (unsigned)(uint32_t)state);
    return (state & ~0xffffffffull) | 5;
}

// ---- conditions ----
// The main menu's rows are built from data: each row's model (idUIWidgetModel_Setting) holds UI commands, one of which
// (isEnabled, +0x168) says whether the row can be changed. NVIDIA Reflex's rows ask
// idUICommand_CheckStreamlineFeatureSupported (Run_Impl F_141d4cfb0: feature +0x148, comparison +0x14c, value +0x150),
// which reads the mask of supported Streamline features (word 0x149a1cd9c; Reflex = bit 4). Reflex does nothing on a
// Mac, so to this menu check it is unsupported; the mask itself still says supported, as frame generation turns
// Reflex on through it (idUICommand_EnforceReflexDependency, src/render/rn_streamline.m answers it).
// RT_UI_TEXT_LOG=1 also logs each condition the menu checks (this one, CheckCvarBool, CheckSettingBool) with the
// address it was called from, once per pair.
enum { FEATURE_REFLEX = 2 };
static void log_condition(const char *kind, const char *what, uint64_t a, uint64_t b, uint64_t from) {
    if (!text_log_on()) return;
    static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
    static uint64_t seen[512];
    static int nseen;
    uint64_t key = from * 31 + a * 7 + b + (uint64_t)(uintptr_t)kind;
    for (const char *s = what; s && *s; s++) key = key * 131 + (uint8_t)*s;
    os_unfair_lock_lock(&lock);
    for (int i = 0; i < nseen; i++)
        if (seen[i] == key) { os_unfair_lock_unlock(&lock); return; }
    bool fresh = nseen < 512;
    if (fresh) seen[nseen++] = key;
    os_unfair_lock_unlock(&lock);
    if (fresh) rt_log("[menu] condition %s %s (%llu, %llu) from %llx\n", kind, what ? what : "", (unsigned long long)a,
                      (unsigned long long)b, (unsigned long long)from);
}
static void name_at(uint64_t at, char *text, size_t size) {   // a guest C string, read with checks
    uint64_t p = 0;
    if (!safe_read(at, &p, 8) || !p || !safe_read(p, text, size - 1)) { strcpy(text, "?"); return; }
    text[size - 1] = 0;
    if (strspn(text, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_/$.") != strlen(text)) strcpy(text, "?");
}
uint64_t menu_streamline_mask(uint64_t feature, uint64_t compare, uint64_t value, uint64_t sp) {
    uint64_t mask = *(uint16_t *)PTR(0x149a1cd9cull);
    char what[16];
    snprintf(what, sizeof what, "feature%u", (unsigned)(uint32_t)feature);
    log_condition("streamline", what, (uint32_t)compare, (uint32_t)value, *(uint64_t *)PTR(sp));
    if ((uint32_t)feature == FEATURE_REFLEX) mask &= ~4ull;
    return mask;
}
void menu_check_cvar(uint64_t cvar, uint64_t value, uint64_t from) {
    if (!text_log_on()) return;
    char name[96];
    name_at(cvar + 0x28, name, sizeof name);
    log_condition("cvar", name, value, 0, from);
}
void menu_check_setting(uint64_t decl, uint64_t value, uint64_t from) {
    if (!text_log_on()) return;
    char name[128];
    name_at(decl + 8, name, sizeof name);
    log_condition("setting", name, value, 0, from);
}

// Present From Compute's row (asyncPresent) has no isEnabled command in the data, and the row widget's
// enabled-state update (F_141eb4490, idUIWidget_Setting vtable slot 18) and its style choice (F_141eadd10: the greyed
// look) take a row without one as enabled; patches.txt asks menu_row_enabled there instead, and in the same handler's
// greying of the row's control (which looks at the row's state from an earlier pass, 141eb4723), which says no for that row. Rows are told apart by their title decl's name; the last answer is kept.
enum { MODEL_TITLE = 0x28 };
uint64_t menu_row_enabled(uint64_t model) {
    static _Atomic uint64_t last;   // the model | its answer (models are 8-byte aligned)
    uint64_t seen = last;
    if (model && (seen & ~1ull) == model) return seen & 1;
    char name[96] = "";
    uint64_t decl = 0;   // the title decl; its name at +8
    if (safe_read(model + MODEL_TITLE, &decl, 8) && decl) name_at(decl + 8, name, sizeof name);
    uint64_t enabled = strcmp(name, "ui/settings/video/async_present_title") != 0;
    last = model | enabled;
    static atomic_int logged;
    if (!enabled && !atomic_exchange(&logged, 1))
        rt_log("[menu] Present From Compute: greyed out (row %llx)\n", (unsigned long long)model);
    return enabled;
}
// The style choice (F_141eadd10) after isEnabled ran: al = its answer. Logged once per row title with RT_UI_TEXT_LOG=1.
uint64_t menu_row_style(uint64_t model, uint64_t answer) {
    uint64_t ours = menu_row_enabled(model);
    if (text_log_on()) {
        char name[96] = "";
        uint64_t decl = 0;
        if (safe_read(model + MODEL_TITLE, &decl, 8) && decl) name_at(decl + 8, name, sizeof name);
        log_condition("style", name[0] ? name : "(no title)", answer & 0xff, ours, model);
    }
    return ours ? answer : (answer & ~0xffull);
}

// The toggle control (idUIWidget_Radio_Buttons, its state call F_141dcc710) asks its own model whether it is enabled
// (model +0x4e0) on every refresh, not the row, and so turns Present From Compute's greyed control back to normal.
// The row handler (patches.txt 141eb4753) tells which control is that row's; it is asked there for every row with a
// control, so a control reused for another row leaves the list.
static _Atomic uint64_t greyed_controls[8];
void menu_row_control(uint64_t ref, uint64_t control) {
    uint64_t model = 0;
    if (!control || !ref || !safe_read(ref + 8, &model, 8) || !model) return;
    bool grey = !menu_row_enabled(model);
    for (int i = 0; i < 8; i++) {
        uint64_t had = greyed_controls[i];
        if (had == control) { if (!grey) greyed_controls[i] = 0; return; }
    }
    if (!grey) return;
    for (int i = 0; i < 8; i++) {
        uint64_t none = 0;
        if (atomic_compare_exchange_strong(&greyed_controls[i], &none, control)) return;
    }
    greyed_controls[0] = control;
}
uint64_t menu_control_enabled(uint64_t control) {
    for (int i = 0; i < 8; i++)
        if (greyed_controls[i] == control) return 0;
    return 1;
}

static uint64_t find_setting(CPU *c, const char *name) {
    uint64_t system = *(uint64_t *)PTR(G_SETTINGS);
    uint64_t args[2] = { system, (uint64_t)(uintptr_t)name };
    return guest_call(c, *(uint64_t *)PTR(*(uint64_t *)PTR(system) + VT_FIND), 2, args);
}

// Once, when the game has read its command line (patches.txt, 14213ba8a, with rn_console_apply).
void menu_apply(CPU *c) {
    setting_aa = find_setting(c, "r_antialiasing");
    setting_dlss_offered = find_setting(c, "ui_settings_dummy_dlss_enabled");
    if (setting_dlss_offered) {
        uint64_t args[3] = { setting_dlss_offered, (uint64_t)(uintptr_t)"1", 1 };
        guest_call(c, G_SETTING_SET, 3, args);
    } else rt_log("[menu] the game has no ui_settings_dummy_dlss_enabled\n");
    if (!setting_aa) rt_log("[menu] the game has no r_antialiasing\n");
    setting_async_present = find_setting(c, "r_presentFromAsync");
    if (setting_async_present) {
        uint64_t args[3] = { setting_async_present, (uint64_t)(uintptr_t)"0", 1 };
        guest_call(c, G_SETTING_SET, 3, args);
    } else rt_log("[menu] the game has no r_presentFromAsync\n");
}

// Wherever the game sets a setting (rn_console_value, patches.txt 14214d5aa): the value to use.
uint64_t menu_setting_value(uint64_t setting, uint64_t value) {
    if (!setting || !value) return value;
    if (setting == setting_dlss_offered) return (uint64_t)(uintptr_t)"1";
    if (setting == setting_async_present) return (uint64_t)(uintptr_t)"0";
    if (setting == setting_aa) {
        const char *v = (const char *)PTR(value);
        if (!strcmp(v, "3") || !strcmp(v, "4")) {
            rt_log("[menu] r_antialiasing %s (%s) -> 2 (MetalFX)\n", v, v[0] == '3' ? "FSR" : "XeSS");
            return (uint64_t)(uintptr_t)"2";
        }
    }
    return value;
}

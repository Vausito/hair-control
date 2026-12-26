// Hair Control (tie_up_hair.asi): wear Lucia's or Jason's hair tied up or loose, when their hairstyle has both versions in the game.
// GTA VI v1.0.2.1, plugin for VISE (ViceHook API). Nothing on the disk is modified.
// In the wheel (ITEMS tab, Outfits, on foot) a native prompt offers it: the game's "drop" button, Ctrl or B. PUT ON is left alone.
// A key or pad buttons of the player's choice do the same, anywhere on foot, or in the wheel: there they take the place of the game's
// button, and the prompt shows them. The pictures of keys are in the mod (icons.h): they are added to the game's icon movie in memory.
// It does what the game does: change the state of the hair piece, then ask the game to dress the character again.
// When the game unties the hair on its own (loading a save, a mission), the player's choice is put back.
// At home the game ties the hair by itself (lounge clothes). If the player untied that hairstyle, its script is told "no other version": it leaves it.
#define NOMINMAX
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "vicehook.h"
#include "icons.h"
typedef unsigned char u8; typedef unsigned u32; typedef unsigned long long u64;

static const u32 LUCIA = 0xD058819F, JASON = 0x072B3FF4;
static const u32 LOOKS = 0x3DB5F65A;  // body, hair, makeup (not the clothes)
static const u32 HAIR = 0x864B03AE, TIED = 0xC9DA2588, LOOSE = 0x44E21C90;  // hair, tieup, base

static char g_log[MAX_PATH], g_file[MAX_PATH], g_cfg[MAX_PATH];  // log, the player's choices, settings
static u8* g_game = 0;
static void say(const char* f, ...) {
    static int lines = 0; if (++lines > 3000) return;
    char b[1200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
    SYSTEMTIME t; GetLocalTime(&t);
    if (FILE* o = fopen(g_log, "a")) { fprintf(o, "%02d:%02d:%02d.%03d %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, b); fclose(o); }
}
// Reads memory without ever raising an exception (the runners log every exception, even a handled one).
static bool peek(u64 s, void* d, size_t n) { SIZE_T g = 0; return s > 0xFFFF && ReadProcessMemory(GetCurrentProcess(), (void*)s, d, n, &g) && g == n; }
static u64 fnv(const u8* p, unsigned n) { u64 x = 0xcbf29ce484222325ULL; for (unsigned i = 0; i < n; i++) x = (x ^ p[i]) * 0x100000001b3ULL; return x; }

// ---- the game ----
static const u64 R_OUTFIT = 0x1143140;   // (handle) -> outfit {.., +4 count, +8 pieces of 8 bytes}
static const u64 R_STATES = 0x3E46030;   // (table 0, piece, {room, count, list}) -> the states a piece offers
static const u64 R_REDRESS = 0x27C6390;  // (character) -> asks the game's scripts to dress the character again
static const u64 R_LOCK = 0xAAD44E0, R_ENTER = 0x4B40, R_LEAVE = 0x4D9DAB0;  // the lock all these natives take
static const u64 R_MISSION = 0x98F84A8;  // 0 outside missions
static const u64 R_POST = 0x1B96760;     // (queue, screen, message): interface messages
static const u64 R_POST_IN = 0x1B9676C;  // the same, past its first instructions: still the game's when another mod (EatMe) put a jump at the start
static const u64 R_LIST_NATIVE = 0x3E856A0, R_LIST = 0x3EB1F00;  // native "which states does this piece offer?" -> (table, piece) -> a script list, or 0
static const u32 A_LIST = 0x3E856C6;     // the call between the two, under the game's lock
static const u64 R_SCREENS = 0x999ABD8;  // screen manager {+20 table, +28 count}
static const u64 R_VISIBLE = 0x4DF8430;  // method +28 of a normal screen
static const u64 R_NOTIFY = 0x44D1200;   // (kind, address): a script says this interface setting changed
static const u64 R_TEXT = 0x17593B0;     // (&result, words) -> text object holding a copy of the words
static const u64 R_TEXT_VT = 0x6501820;  // text object {.., +8 type, +10 type, +18 entry}; the entry points to the words at +10
static const u64 R_PIN = 0x5171EC0, R_UNPIN = 0x5171EF0;  // hold a script object in place (the garbage collector moves them), let go
static const u64 R_YOUNG = 0xABCE178, R_HEAP = 0xABCE1E8, R_CARDS = 0xABCE1F8;  // garbage collector: young objects (2 MB), heap (16 MB), card marks
static const u32 A_POST[] = {0x2324B83, 0x233A7BF}, A_NOTIFY = 0x44CC977;       // the calls to R_POST (tile focused) and R_NOTIFY we go through
struct Sig { u64 at, hash; };            // fingerprint of 16 bytes, to recognise the game version
static const Sig SIGS[] = {{R_OUTFIT, 0x077223AD2B886419ULL}, {R_STATES, 0xF7A947BAB736D51EULL}, {R_REDRESS, 0x1127449930D6EF45ULL}};
// The first 9 bytes of R_PIN and R_UNPIN are "mov rax, gs:[58h]": LMB rewrites these everywhere at start, so look past them.
static const Sig SIGS2[] = {{R_POST, 0x1127B49930D7AD95ULL}, {R_NOTIFY, 0x101B9B0B414465A1ULL}, {R_TEXT, 0x88BFED0E7FA9E6FFULL}, {R_PIN + 9, 0x39321222D5C672BBULL}, {R_UNPIN + 9, 0x595ED12C12BE4CB2ULL}};
static const u64 N_HANDLE = 0x0E21C2761D0FB0EBULL, N_CATEGORY = 0xDD880D8F2B9452E2ULL, N_CHANGE = 0xE06C2F161AC98A65ULL,
                 N_PRESSED = 0xE224B6D0A7FBE8EFULL;  // IS_CONTROL_JUST_PRESSED(0, action)
static const u64 NATIVES[] = {N_PRESSED, N_HANDLE, N_CATEGORY, N_CHANGE, 0x6471F11FF69D8A77ULL, 0xCFF4391AEED220A9ULL, 0x9351E011CE38F58EULL,
    0xD1F0E9882BD42914ULL, 0x18AFB44582A4E077ULL, 0xE2DA35F466854298ULL, 0xAD6886E212DF34E0ULL, 0x0430B50DC8065BD9ULL, 0xB7CB1BED799F158EULL};
template <class F> static F game(u64 r) { return (F)(g_game + r); }

struct States { u32 n, e[40]; bool has(u32 x) const { for (u32 i = 0; i < n; i++) if (e[i] == x) return true; return false; } };
static States states(u32 piece) {
    States r = {}; struct { u32 room, n; u32* list; } s = {40, 0, r.e};
    game<void (*)(void*)>(R_ENTER)(g_game + R_LOCK);
    const u8 ok = game<u8 (*)(u8, u32, void*)>(R_STATES)(0, piece, &s);
    game<void (*)(void*)>(R_LEAVE)(g_game + R_LOCK);
    r.n = ok && s.n <= 40 ? s.n : 0; return r;
}
struct Hair { u32 outfit, piece, state; int count; };  // count: hair pieces found (-1: looks not ready)
static Hair hair(u32 who) {
    Hair c = {0, 0, 0, -1};
    c.outfit = vh::invoke<u32>(N_HANDLE, who, LOOKS); if (!c.outfit || (c.outfit & 0xFFFF) == 0xFFFF) return c;
    u8* t = game<u8* (*)(u32)>(R_OUTFIT)(c.outfit); struct { u32 x, n; u64 list; } h; u32 p[128][2];
    if (!t || !peek((u64)t, &h, sizeof h) || !h.n || h.n > 128 || !peek(h.list, p, 8ull * h.n)) return c;
    c.count = 0;
    for (u32 i = 0; i < h.n; i++) if (p[i][0] && vh::invoke<u32>(N_CATEGORY, p[i][0]) == HAIR && !c.count++) { c.piece = p[i][0]; c.state = p[i][1]; }
    return c;
}
static const char* name(u32 e) { return e == TIED ? "tied" : e == LOOSE ? "loose" : "other"; }
static const char* name_of(u32 who) { return who == JASON ? "Jason" : "Lucia"; }

// ---- can we act now? ----
static u32 played() {  // the character being played, 0 if neither
    const Ped p = PLAYER::PLAYER_PED_ID(); if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return 0;
    for (u32 h : {LUCIA, JASON}) { const Entity r = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(h); if (r.valid() && PERSCHAR::_GET_PERSCHAR_PED_INDEX(r) == p) return h; }
    return 0;
}
static bool in_mission() { u8 m = 1; return !peek((u64)g_game + R_MISSION, &m, 1) || m; }
static const char* blocked(u32 who) {  // 0: nothing in the way
    if (!who) return "not right now";
    if (in_mission()) return "not during a mission";
    if (STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || !CAM::IS_SCREEN_FADED_IN() || !CAM::IS_GAMEPLAY_CAM_RENDERING()) return "not right now";
    const Ped p = PLAYER::PLAYER_PED_ID();
    if (ENTITY::IS_ENTITY_DEAD(p)) return "not right now";
    if (PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) return "only on foot";
    return 0;
}

// ---- the player's choice ----
struct Track { Hair seen; u32 before[2], choice; ULONGLONG again; int times; ULONGLONG since; bool mission; volatile u32 loose; };
// seen: last known; before: {piece, its state before we tied it}; choice: the piece the player wants tied (0: none); again: when to put it back
// loose: the piece the player untied, the game may not tie it (0: none). Each is about that hairstyle only
static Track g_track[2] = {{{0, 0, 0, -1}}, {{0, 0, 0, -1}}};
static Track& track(u32 who) { return g_track[who == JASON]; }
static volatile bool g_guard = false;  // the game's own tying goes through us
// First line: tied (all that 1.0.0 knows). Second line: untied.
static void save() { if (FILE* f = fopen(g_file, "w")) { fprintf(f, "%08X %08X\n%08X %08X\n", g_track[0].choice, g_track[1].choice, g_track[0].loose, g_track[1].loose); fclose(f); } }
static void load() {
    u32 v[4] = {}; int n = 0; if (FILE* f = fopen(g_file, "r")) { n = fscanf(f, "%x %x %x %x", &v[0], &v[1], &v[2], &v[3]); fclose(f); }
    for (int i = 0; i < 2; i++) { g_track[i].choice = n >= 2 ? v[i] : 0; g_track[i].loose = n == 4 && v[2 + i] != g_track[i].choice ? v[2 + i] : 0; }
}
static void message(const char* t) { char b[200]; snprintf(b, sizeof b, "Hair: %s", t); showNotification(b); }

static bool write(u32 who, const Hair& c, u32 want) {
    if (!vh::invoke<bool>(N_CHANGE, c.outfit, (u64)c.piece | (u64)want << 32)) { say("the game refused the change"); return false; }
    Track& v = track(who); if (want == TIED && c.state != TIED) { v.before[0] = c.piece; v.before[1] = c.state; }
    v.seen = c; v.seen.state = want;
    game<void (*)(u32)>(R_REDRESS)(who);
    say("%s: hair %08X, %s -> %s", name_of(who), c.piece, name(c.state), name(want)); return true;
}
static u32 untied(const Track& v, const Hair& c, const States& e) {  // the state to go back to: the one before we tied it, else loose, else any other. 0: none
    u32 want = v.before[0] == c.piece && v.before[1] != TIED && e.has(v.before[1]) ? v.before[1] : e.has(LOOSE) ? LOOSE : 0;
    for (u32 i = 0; i < e.n && !want; i++) if (e.e[i] != TIED) want = e.e[i];
    return want;
}
static void toggle(bool prompt = false) {  // prompt: asked from the wheel, where the new text is answer enough
    const u32 who = played();
    if (const char* q = blocked(who)) { message(q); return; }
    Track& v = track(who); const Hair c = hair(who);
    if (c.count < 1) { say("no hair piece found (%d)", c.count); message("not ready, try again"); return; }
    const States e = states(c.piece);
    if (!e.has(TIED)) { message("this hairstyle can't be tied up"); return; }
    u32 want = TIED;
    if (c.state == TIED) {
        want = untied(v, c, e);
        if (!want) { message("this hairstyle is always tied up"); return; }
    }
    const u32 old = v.loose; if (want != TIED) v.loose = c.piece; else if (old == c.piece) v.loose = 0;  // before the change: the game may answer it at once
    if (!write(who, c, want)) { v.loose = old; message("the game refused"); return; }
    v.choice = want == TIED ? c.piece : 0; v.again = 0; v.times = 0; save();
    if (!prompt) message(want == TIED ? "tied up" : "untied");
}
// Is the hair not as the player left it? Without the guard the game would tie it again at once: no fight.
static bool wrong(const Track& v, const Hair& c) { return c.state == TIED ? g_guard && c.piece == v.loose : c.piece == v.choice; }
static void watch() {  // did the game change the hair on its own?
    const u32 who = played(); if (!who) return;
    Track& v = track(who); const Hair c = hair(who); if (c.count < 1) return;
    const bool m = in_mission(), after = v.mission && !m, changed = c.piece != v.seen.piece || c.state != v.seen.state; v.mission = m;
    if ((changed || after) && !m && wrong(v, c)) v.again = GetTickCount64() + (v.seen.count < 0 ? 8000 : after ? 3000 : 1000);
    if (changed) say("%s, %s: hair %08X, %s%s", name_of(who), v.seen.count < 0 ? "start" : c.piece == v.seen.piece ? "changed by the game" : "new hairstyle", c.piece, name(c.state), m ? ", in a mission" : "");
    v.seen = c;
}
static void put_back(u32 who, ULONGLONG t) {  // never in a mission, 3 times a minute at most
    Track& v = track(who); if (!v.again || t < v.again || blocked(who)) return;
    v.again = 0; const Hair c = hair(who);
    if (c.count < 1 || !wrong(v, c)) return;
    const States e = states(c.piece); const u32 want = c.state == TIED ? untied(v, c, e) : e.has(TIED) ? TIED : 0; if (!want) return;
    if (t - v.since > 60000) { v.since = t; v.times = 0; }
    if (v.times++ >= 3) { say("the game keeps changing it: leaving it"); return; }
    say("putting the player's choice back"); write(who, c, want);
}

// ---- the game's own tying, at home ----
// All of it goes through one function of the script "gamemodes". It first asks which states the piece offers; without an answer it does nothing at all.
// Which script is asking? Before each native the interpreter stores where it is in the top frame: [thread+48] -> {code address, program},
// the thread being in the game's TLS block. Program: name +10, code +E8, size +F8.
static const u32 GAMEMODES = 0x17CA1D94, ASKS = 0x2181AF, ASKS_END = 0x2181C0;
static bool caller(u32& prog, u32& at) {
    static int slot = -1; const u64 tls = __readgsqword(0x58); if (!tls) return false;
    for (int i = slot < 0 ? 0 : slot; i < (slot < 0 ? 128 : slot + 1); i++) {
        u64 block, th, top, q[2], code; u32 size; if (!peek(tls + 8ull * i, &block, 8)) break;
        if (!block || !peek(block + 0x1478, &th, 8) || !th || !peek(th + 0x48, &top, 8) || !top || !peek(top, q, 16) || !q[0] || !q[1]) continue;
        if (!peek(q[1] + 0x10, &prog, 4) || !peek(q[1] + 0xE8, &code, 8) || !peek(q[1] + 0xF8, &size, 4) || !prog || q[0] < code || q[0] >= code + size) continue;
        at = (u32)(q[0] - code); slot = i; return true;
    }
    return false;
}
static volatile LONG g_kept = 0;  // times the game was told no
static void* on_list(u8 table, u32 piece) {  // called by the game under its lock: short, and no log from here
    if (piece && (piece == g_track[0].loose || piece == g_track[1].loose) && !in_mission()) {
        u32 prog, at; if (caller(prog, at) && prog == GAMEMODES && at >= ASKS && at <= ASKS_END) { InterlockedIncrement(&g_kept); return 0; }
    }
    return game<void* (*)(u8, u32)>(R_LIST)(table, piece);
}
static void tell_kept(ULONGLONG t) {  // in the log, once a minute at most
    static LONG told = 0; static ULONGLONG next = 0; const LONG n = g_kept; if (n == told || t < next) return;
    say("the game wanted to tie the hair the player untied: kept loose (%ld)", n - told); told = n; next = t + 60000;
}

// ---- keys and pad buttons ----
struct Combo { WORD b; bool lt, rt; };  // XInput bits, and the two triggers
struct Button { DWORD key; Combo pad; bool was; volatile LONG press; };
static Button g_foot = {'L'}, g_wheel = {0};  // anywhere on foot; on our prompt in the wheel, instead of the game's own button
struct Name { const char* n; DWORD v; };
static const Name KEYS[] = {{"INSERT", VK_INSERT}, {"DELETE", VK_DELETE}, {"HOME", VK_HOME}, {"END", VK_END}, {"PAGEUP", VK_PRIOR}, {"PAGEDOWN", VK_NEXT}};
static const DWORD LT = 0x10000, RT = 0x20000;
static const Name PADS[] = {{"UP", 1}, {"DOWN", 2}, {"LEFT", 4}, {"RIGHT", 8}, {"MENU", 0x10}, {"VIEW", 0x20}, {"L3", 0x40}, {"R3", 0x80}, {"LB", 0x100}, {"RB", 0x200}, {"LT", LT}, {"RT", RT},
    {"A", 0x1000}, {"B", 0x2000}, {"X", 0x4000}, {"Y", 0x8000}, {"CROSS", 0x1000}, {"CIRCLE", 0x2000}, {"SQUARE", 0x4000}, {"TRIANGLE", 0x8000}, {"L1", 0x100}, {"R1", 0x200}, {"L2", LT}, {"R2", RT}, {"OPTIONS", 0x10}, {"SHARE", 0x20}};
template <size_t N> static DWORD find(const Name (&t)[N], const char* w) { for (const Name& n : t) if (!strcmp(n.n, w)) return n.v; return 0; }
static DWORD key_code(const char* k) {  // "L", "7", "F6", "NUM5", "HOME"; 0: not a key
    if (((*k >= 'A' && *k <= 'Z') || (*k >= '0' && *k <= '9')) && !k[1]) return (DWORD)*k;
    int n = 0, end = 0;
    if (sscanf(k, "F%2d%n", &n, &end) == 1 && !k[end] && n >= 1 && n <= 12) return VK_F1 + n - 1;
    if (!strncmp(k, "NUM", 3) && k[3] >= '0' && k[3] <= '9' && !k[4]) return VK_NUMPAD0 + k[3] - '0';
    return find(KEYS, k);
}
static Combo pad_code(const char* k) {  // "R3" or "LB+DOWN"; all zero: not understood
    DWORD all = 0; char b[64]; snprintf(b, sizeof b, "%s", k);
    for (char* w = strtok(b, "+"); w; w = strtok(0, "+")) { const DWORD v = find(PADS, w); if (!v) return {}; all |= v; }
    return {(WORD)all, (all & LT) != 0, (all & RT) != 0};
}
// The pad, as the game itself has it: whatever the layer reads (Xbox, PlayStation, a virtual pad) ends up there. ViceHook does not see them all
// (a DualSense read by LMB itself, for one), so it is only asked if the game's pads are not where they should be.
static const u64 R_PADS = 0x9AB1CE0, R_PAD_VT = 0x65F1CC0; static const int PAD_SIZE = 0x4B0, PADS_N = 4;  // {type, .., +48 triggers 0..1, +45C connected, +498 sticks -1..1, +4A8 buttons}
static VhPad pad_state() {
    static const WORD BIT[16] = {0, 0, 0x100, 0x200, 0x8000, 0x2000, 0x1000, 0x4000, 0x20, 0x40, 0x80, 0x10, 1, 8, 2, 4};  // triggers, LB RB Y B A X, View L3 R3 Menu, up right down left
    VhPad o = {}; bool known_ = false; u8 d[PAD_SIZE];
    for (int i = 0; i < PADS_N; i++) {
        if (!peek((u64)g_game + R_PADS + i * PAD_SIZE, d, PAD_SIZE) || *(u64*)d != (u64)g_game + R_PAD_VT) continue;
        known_ = true; if (!d[0x45C]) continue;
        const u32 b = *(u32*)(d + 0x4A8); const float *t = (float*)(d + 0x48), *s = (float*)(d + 0x498);
        for (int k = 2; k < 16; k++) if (b >> k & 1) o.buttons |= BIT[k];
        auto far_ = [](float v) { return v > 0.4f || v < -0.4f; };
        if (t[0] > 0.1f && t[0] <= 1.1f) o.leftTrigger = t[0] >= 1 ? 255 : (BYTE)(t[0] * 255);
        if (t[1] > 0.1f && t[1] <= 1.1f) o.rightTrigger = t[1] >= 1 ? 255 : (BYTE)(t[1] * 255);
        if (far_(s[0]) || far_(s[1]) || far_(s[2]) || far_(s[3])) o.thumbLX = 32767;  // moved: that is all we ask
    }
    if (!known_) getPadState(&o);
    return o;
}
static bool down_on(const Combo& c, const VhPad& p) { return (c.b || c.lt || c.rt) && (p.buttons & c.b) == c.b && (!c.lt || p.leftTrigger > 100) && (!c.rt || p.rightTrigger > 100); }
static bool pressed(Button& b, const VhPad& p) {  // the key, or the moment the last button of the combination goes down
    const bool now = down_on(b.pad, p);
    const bool edge = now && !b.was; b.was = now; return InterlockedExchange(&b.press, 0) != 0 || edge;
}
static void on_key(DWORD k, WORD, BYTE, BOOL, BOOL alt, BOOL before, BOOL up) {
    if (up || before || alt) return;
    for (Button* b : {&g_foot, &g_wheel}) if (b->key && k == b->key) InterlockedExchange(&b->press, 1);
}
static void setting(const char* n, const char* v) {
    Button& b = strncmp(n, "wheel_", 6) ? g_foot : g_wheel; const char* w = &b == &g_wheel ? n + 6 : n; const bool none = !*v || !strcmp(v, "NONE");
    if (!strcmp(w, "key")) { b.key = none ? 0 : key_code(v); if (!none && !b.key) say("settings: %s=%s is not a key I know: none", n, v); }
    else if (!strcmp(w, "pad") && w != n && strchr(v, '+')) { b.pad = {}; say("settings: %s=%s: one button only here: none", n, v); }  // two pictures overlap on the prompt
    else if (!strcmp(w, "pad")) { b.pad = none ? Combo{} : pad_code(v); if (!none && !b.pad.b && !b.pad.lt && !b.pad.rt) say("settings: %s=%s is not a pad button I know: none", n, v); }
    else say("settings: %s is not a setting I know", n);
}
static void settings() {
    FILE* f = fopen(g_cfg, "r"); if (!f) { say("no settings file: key L"); return; }
    char l[256]; while (fgets(l, sizeof l, f)) {
        char c[256]; int k = 0; for (char* q = l; *q && *q != '#'; q++) if (!strchr(" \t\r\n", *q)) c[k++] = *q;
        c[k] = 0; char* e = strchr(c, '='); if (!e) continue;
        *e = 0; _strlwr(c); _strupr(e + 1); setting(c, e + 1);
    }
    fclose(f);
}

// ---- the prompt's picture ----
// The game asks for the pictures of an action by name, and gets a list of numbers; number N is drawn by the class Main_Button_N of
// "input_icons.gfx", a small movie every screen loads. The layers (LMB, VODKA) and truekeys give a movie of their own instead. We come after
// them: whatever movie the game is about to load, it gets a copy with our key added at the end. Its own pictures stay as they are.
static const u64 R_MOVIE = 0x1A30040, R_MOVIE_SLOT = 0x62F3388;  // (this, &address, {kind, name}): where to load a movie from; the pointer to it
static const u64 R_ASSIGN = 0xEBBA60, R_COOKIE = 0x67E2038;      // sets an interface string; the compiler's cookie, changed as soon as the game starts
static const u32 A_ICONS[2] = {0x1BE3E06, 0x1BE4755};            // the two calls "which pictures for this action?" (this, name, list)
static const Sig SIGS_MOVIE[] = {{R_MOVIE, 0x4999e35eacead259ULL}, {R_ASSIGN, 0x81b00e549b87b67bULL}}, SIGS_ICONS[] = {{0x1BE3DF7, 0x5afbaf4c47463198ULL}, {0x1BE4746, 0xfa7dacf0c2a1f3cdULL}};
static volatile LONG g_pad_used = 0, g_here = 0, g_ours = 0;     // last device: pad; Outfits focused; our text in place
static volatile LONG g_picture = 0;                              // the game has loaded a movie with our key in it
static bool g_icons_ok = false;                                  // we answer "which pictures"
typedef void (*MovieFn)(void*, u64*, const u64*); typedef u8 (*IconsFn)(void*, const char*, u32*);
static MovieFn g_movie_next = 0; static IconsFn g_icons_next[2] = {};
struct Made { u64 hash; u32 from, size; const u8* movie; };      // size 0: not the icon movie, or not one we can read
static Made g_made[16]; static int g_nmade = 0; static SRWLOCK g_lock = SRWLOCK_INIT;

static u32 u32_at(const u8* p) { u32 v; memcpy(&v, p, 4); return v; }
static const u8* find_text(const u8* d, size_t n, const char* t) { const size_t k = strlen(t); for (size_t i = 0; i + k <= n; i++) if (d[i] == (u8)*t && !memcmp(d + i, t, k)) return d + i; return 0; }
static u8* with_key(const u8* d, u32 n, DWORD key, u32* size) {  // a copy of the icon movie with this key's picture; 0: leave the movie alone
    int k = 0; while (k < (int)(sizeof ICON_KEYS / sizeof *ICON_KEYS) && ICON_KEYS[k].key != key) k++;
    if (k == sizeof ICON_KEYS / sizeof *ICON_KEYS || n < 32 || memcmp(d, "GFX", 3) || u32_at(d + 4) != n || !find_text(d, n, "input_icons.Main_Button_") || !find_text(d, n, "SpriteAsset")) return 0;
    u32 at = 8 + (5 + 4 * (d[8] >> 3) + 7) / 8 + 4, put = 0;
    while (at + 2 <= n) {  // every tag, to find where the first frame ends and to be sure our numbers are free
        const u32 start = at, h = d[at] | d[at + 1] << 8, code = h >> 6; u32 len = h & 63; at += 2;
        if (len == 63) { if (at + 4 > n) return 0; len = u32_at(d + at); at += 4; }
        if (len > n - at) return 0;
        static const u8 DEFINES[] = {2, 6, 7, 10, 11, 14, 20, 21, 22, 32, 33, 34, 35, 36, 37, 39, 46, 48, 60, 75, 83, 84, 87, 90, 91};
        if (code < 256 && memchr(DEFINES, (int)code, sizeof DEFINES) && len >= 2 && (u32)(d[at] | d[at + 1] << 8) >= ICON_FIRST_ID) return 0;
        if (!put && code <= 1) put = start;
        at += len; if (!code) break;
    }
    if (!put) return 0;
    const u32 more = ICON_KEYS[k].size, all = n + more; u8* m = (u8*)malloc(all); if (!m) return 0;
    memcpy(m, d, put); memcpy(m + put, ICON_DATA + ICON_KEYS[k].at, more); memcpy(m + put + more, d + put, n - put); memcpy(m + 4, &all, 4);
    *size = all; return m;
}
static Made made(u64 from, u32 n) {  // each different movie is copied once and kept for good: the game reads it whenever it likes
    u8* d = n >= 32 && n <= 16u << 20 ? (u8*)malloc(n) : 0; Made m = {}; if (!d) return m;
    if (peek(from, d, n)) {
        m.hash = fnv(d, n); m.from = n; bool known = false; AcquireSRWLockExclusive(&g_lock);
        for (int i = 0; i < g_nmade; i++) if (g_made[i].hash == m.hash && g_made[i].from == n) { m = g_made[i]; known = true; }
        if (!known && g_nmade < 16) {
            m.movie = with_key(d, n, g_wheel.key, &m.size); g_made[g_nmade++] = m;
            say(m.movie ? "icon movie: %u bytes, ours %u" : "icon movie of %u bytes not understood: left alone", n, m.size);
        }
        ReleaseSRWLockExclusive(&g_lock);
    }
    free(d); return m;
}
static const char* text_of(u64 string) { const u64 t = (string & ~3ull) + 12; u8 q[4]; return string > 3 && peek(t, q, 4) ? (const char*)t : ""; }
static void on_movie(void* self, u64* out, const u64* where) {  // called by the game, from any thread that loads a movie
    g_movie_next(self, out, where);
    if (!out || !where || ((u32)*where != 3 && (u32)*where != 1) || !strstr(text_of(where[1]), "input_icons")) return;
    u64 from = 0; u32 n = 0; if (sscanf(text_of(*out), "memory:$%llx,%u,", &from, &n) != 2) return;
    const Made m = made(from, n); if (!m.movie) return;
    char t[96]; snprintf(t, sizeof t, "memory:$%016llX,%u,0:tie_up_hair_icons", (u64)m.movie, m.size);
    game<void (*)(u64*, const char*)>(R_ASSIGN)(out, t); InterlockedExchange(&g_picture, 1);
}
static bool set_slot(void* f) {
    void** p = (void**)(g_game + R_MOVIE_SLOT); DWORD old; if (!VirtualProtect(p, 8, PAGE_READWRITE, &old)) return false;
    InterlockedExchangePointer(p, f); VirtualProtect(p, 8, old, &old); return true;
}
static bool known(const Sig& s) { u8 q[16]; return peek((u64)g_game + s.at, q, 16) && fnv(q, 16) == s.hash; }
static int hook_movie() {  // 0: not yet, 1: done, -1: never
    if (!g_game && !(g_game = (u8*)getGameBase())) return 0;
    u64 c = 0, next = 0; if (!peek((u64)g_game + R_COOKIE, &c, 8) || !c || c == 0x2B992DDFA232ULL) return 0;  // the game has not started: a layer may still want to put its own first
    for (const Sig& s : SIGS_MOVIE) if (!known(s)) { say("the game's code differs at %llX: no picture for the key", s.at); return -1; }
    if (!peek((u64)g_game + R_MOVIE_SLOT, &next, 8) || next < 0x10000) return -1;
    g_movie_next = (MovieFn)next; if (!set_slot((void*)on_movie)) { say("protected memory (error %lu): no picture for the key", GetLastError()); return -1; }
    say("icon movie: listening, %s", next == (u64)g_game + R_MOVIE ? "the game's own" : "after the layer's"); return 1;
}
static DWORD WINAPI early(LPVOID) { for (int i = 0; i < 120000 && !hook_movie(); i++) Sleep(5); return 0; }  // before the first screen, seconds after the game starts

static bool some(const Combo& c) { return c.b || c.lt || c.rt; }
static bool drawn() { return g_icons_ok && (g_pad_used ? some(g_wheel.pad) : g_wheel.key && g_picture); }  // does the prompt show the player's own button?
static u32 pictures(u32* n) {  // the numbers to draw, six at most
    if (!g_pad_used) { n[0] = ICON_FIRST + g_wheel.key; return 1; }
    static const struct { u32 b, icon; } P[] = {{0x100, 34}, {LT, 35}, {0x200, 36}, {RT, 37}, {0x40, 16}, {0x80, 25}, {1, 4}, {2, 5}, {4, 6}, {8, 7}, {0x1000, 30}, {0x2000, 31}, {0x4000, 32}, {0x8000, 33}, {0x10, 38}, {0x20, 39}};
    const u32 b = g_wheel.pad.b | (g_wheel.pad.lt ? LT : 0) | (g_wheel.pad.rt ? RT : 0); u32 k = 0;
    for (auto& p : P) if ((b & p.b) && k < 6) n[k++] = p.icon;
    return k;
}
static bool is_drop(const char* a) { return a && (strstr(a, "INPUTHC_0xea422238") || strstr(a, "INPUTHC_0xEA422238") || strstr(a, "INPUT_HUD_QUICK_SELECT_DROP_TARGET~") || !strcmp(a, "INPUT_HUD_QUICK_SELECT_DROP_TARGET")); }
template <int I> static u8 on_icons(void* self, const char* action, u32* list) {  // called by the game, on the interface thread
    const u8 r = g_icons_next[I](self, action, list);
    if (!list || !g_here || !g_ours || !drawn() || !is_drop(action)) return r;
    const u32 k = list[6] = pictures(list); list[7] = 5;         // {six numbers, how many, 5: pictures}
    const unsigned short all = (unsigned short)((1u << 2 * k) - 1); memcpy((u8*)list + 0x2D, &all, 2); ((u8*)list)[0x2F] = 0; return 1;  // each picture listens to its press
}
static void device(const VhPad& p, SHORT (WINAPI* down)(int) = GetAsyncKeyState) {  // keyboard and mouse, or pad? The layers turn keys into pad buttons: a key held wins
    static int told = 0;
    for (int k = 1; k < 255; k++) if ((k < 0xC3 || k > 0xDA) && (down(k) & 0x8000)) { if (InterlockedExchange(&g_pad_used, 0) && told++ < 12) say("now on the keyboard (key %02X)", k); return; }
    auto far_ = [](SHORT v) { return v > 12000 || v < -12000; };
    if (p.buttons || p.leftTrigger > 30 || p.rightTrigger > 30 || far_(p.thumbLX) || far_(p.thumbLY) || far_(p.thumbRX) || far_(p.thumbRY))
        if (!InterlockedExchange(&g_pad_used, 1) && told++ < 12) say("now on the pad (buttons %04X)", p.buttons);
}

// ---- the prompt's press ----
// The interface asks "was this action just pressed?" and, if so, sends the prompt a message: that is what plays its sound and the rumble.
// Its animation goes another way, below. When the prompt shows the player's own button, the game's button must not do it, theirs must.
static const u64 R_ACTION = 0x2251F30;                           // (context {+8 its message}, inputs, action, kind, flag) -> pressed
static const u32 DROP_MSG = 0x2DA30EBA;                          // uiInputMessageWheelDropTarget, the message of our prompt
static const u32 A_ACTION = 0x22522AE;                           // the call, for actions with one plain press
static const Sig SIG_ACTION = {0x2251F3E, 0x41542A612F1DB66CULL};
typedef u8 (*ActionFn)(u8*, void*, u32, u32, u8);
static ActionFn g_action_next = 0;
static volatile LONG g_pressed_at = 0;                           // when the player pressed their own button on the prompt (0: no)
static u8 on_action(u8* c, void* in, u32 action, u32 kind, u8 flag) {  // called by the game, on the interface thread
    const u8 r = g_action_next(c, in, action, kind, flag); void* m = *(void**)(c + 8); if (!m) return r;
    u32 name_ = 0; (*(void (***)(void*, u32*))m)[1](m, &name_); if (name_ != DROP_MSG) return r;  // a message tells its name, the game asks it the same way
    static int told[2] = {}; const LONG at = g_pressed_at; const bool ours = g_here && g_ours, fresh = at && (LONG)(GetTickCount() - (DWORD)at) < 250;  // may be 1 ms ahead: 0 is kept for "no"
    if (at && (ours || !fresh)) InterlockedCompareExchange(&g_pressed_at, 0, at);
    if (ours && fresh) { if (told[0]++ < 5) say("prompt: moved by the player's button"); return 1; }
    if (!ours || !drawn()) return r;
    if (r && told[1]++ < 5) say("prompt: the game's button ignored");
    return 0;
}
// The animation: for every prompt on the screen, each frame, the game reads its action and keeps which way it is pushed (two bits per button);
// when that changes, the pictures of the prompt are told "pressed" or "released".
static const u64 R_POLL = 0x2260610;                             // (prompt {+C the name of its message, +18 the bits}, new bits) -> changed
static const u32 A_POLL = 0x22605D7;                             // the only call
static const Sig SIGS_POLL[2] = {{0x22605C7, 0x1386AFABE4298F53ULL}, {R_POLL, 0x42D40622291B8D32ULL}};
typedef u8 (*PollFn)(u8*, const unsigned short*);
static PollFn g_poll_next = 0;
static volatile LONG g_held_at = 0;                              // last time the player's own button was seen down (0: never)
static u8 on_poll(u8* prompt, const unsigned short* bits) {      // called by the game, from its own threads
    const u32 name_ = *(u32*)(prompt + 0xC); static volatile LONG seen[16] = {}, told = 0;
    if (!g_here || !g_ours || !drawn()) return g_poll_next(prompt, bits);
    if (name_ != DROP_MSG) {  // not ours. Until ours has been seen, the log keeps the names of the others: it tells what is wrong if it never comes
        if (!told) for (volatile LONG& s : seen) { if (s == (LONG)name_) break; if (!s) { s = (LONG)name_; say("prompts on the screen: %08X", name_); break; } }
        return g_poll_next(prompt, bits);
    }
    const LONG at = g_held_at; const bool down = at && (LONG)(GetTickCount() - (DWORD)at) < 100;
    const unsigned short mine = down ? 0x5555 : 0;               // "pushed", whichever of its pictures the game looks at
    const u8 r = g_poll_next(prompt, &mine);
    if (r && told < 6) { InterlockedIncrement(&told); say("prompt: picture %s", down ? "pressed" : "released"); }
    else if (!told) { InterlockedIncrement(&told); say("prompt: its picture follows the player's button"); }
    return r;
}

// ---- the wheel ----
static const u32 WHEEL = 0x2C790E9C, FOCUSED = 0x984750E7, CROSS = 0x414EBE8C, PANEL = 0xAAE9639C;  // hud_quick_select, item_focused, the wheel's tiles, WeaponWheelRoot
static const u32 DROP = 0xEA422238;  // INPUT_HUD_QUICK_SELECT_DROP_TARGET
// The wheel's script has one panel object: the focused tile, the tab (0 weapons, 1 items) and several prompts {shown, enabled, text}.
// PUT ON is +13E/+13F/+148 (used to recognise the panel). Ours is +128/+129/+120 ("Drop", "Helmet Style"), which the game leaves empty on Outfits.
static const int TILE = 0xFC, TAB = 0x104, WEAPONS = 0x108, ITEMS = 0x10B, PUT_ON = 0x13E, PUT_ON2 = 0x13F, SHOWN = 0x128, ENABLED = 0x129, TEXT = 0x120, OUTFITS = 3;
static const char* const WORDS[2] = {"Tie Up Hair", "Untie Hair"};
static volatile LONG g_want = 0;  // text wanted (0 none, 1 or 2: WORDS)
static u64 g_type = 0; static u8* g_panel = 0; static bool g_busy = false;

static void tell(u8* p) { game<void (*)(u32, u8*)>(R_NOTIFY)(PANEL, p); }
static LONG our_text(u8* s) {  // is the text already there one of ours?
    u64 o, q[4], m; char b[12];
    if (!peek((u64)(s + TEXT), &o, 8) || !peek(o, q, 32) || q[1] != (u64)g_game + R_TEXT_VT || !peek(q[3] + 0x10, &m, 8) || !peek(m, b, 11)) return 0;
    b[11] = 0; return !strcmp(b, WORDS[0]) ? 1 : !memcmp(b, WORDS[1], 11) ? 2 : 0;
}
static void fill(u8* s) {  // the script has just emptied its prompts: on Outfits, put ours in, the way the script does
    const bool here = *(int*)(s + TILE) == OUTFITS && *(int*)(s + TAB) == 1; const LONG v = g_want;
    g_panel = s; g_here = here; g_ours = 0; if (!here) return;
    if (s[SHOWN]) { g_ours = our_text(s); return; }
    if (!v) return;
    g_busy = true; bool ok = our_text(s) == v;
    if (!ok) {
        const u32 pin = game<u32 (*)(u8*)>(R_PIN)(s); u64 t = 0; game<void (*)(u64*, const char*)>(R_TEXT)(&t, WORDS[v - 1]);
        u64 type = 0; if (t && peek((u64)s, &type, 8) && type == g_type) {
            *(u64*)(s + TEXT) = t; ok = true;
            const u64 y = *(u64*)(g_game + R_YOUNG), at = (u64)(s + TEXT) - *(u64*)(g_game + R_HEAP);
            if (t >= y && t <= y + 0x1FFFFF && at < 0x1000000) (*(u8**)(g_game + R_CARDS))[at >> 9] = 1;  // like the game: an old object now points to a young one
        }
        if (ok) s[SHOWN] = s[ENABLED] = 1;
        if (pin != ~0u) game<void (*)(u32)>(R_UNPIN)(pin);
    } else s[SHOWN] = s[ENABLED] = 1;
    if (ok) { g_ours = v; tell(s + SHOWN); tell(s + ENABLED); tell(s + TEXT); }
    g_busy = false;
}
static void learn(u8* p) {  // recognises the panel by the settings its script writes in a row: +13E, +13F, (text), +150, +151
    static u8* q = 0; static int k = 0;
    if (k == 1 && p == q + 1) k = 2; else if (k == 2 && (p == q + 2 || p == q + 0xA)) {} else if (k == 2 && p == q + 0x12) k = 3;
    else if (k == 3 && p == q + 0x13) {
        k = 0; u8 b[0x110], *s = q - PUT_ON; if (!peek((u64)s, b, sizeof b)) return;
        const int c = *(int*)(b + TILE), o = *(int*)(b + TAB); const u64 t = *(u64*)b;
        if (t < 0x10000 || c < 0 || c > 7 || o < 0 || o > 1 || b[WEAPONS] != (o == 0) || b[ITEMS] != (o == 1)) return;
        g_type = t; say("wheel panel found: %p, type %llX", s, t); fill(s);
    } else if (((u64)p & 7) == 6) { q = p; k = 1; } else k = 0;
}
static void on_notify(u32 kind, u8* p) {  // called by the game, on the script thread
    game<void (*)(u32, u8*)>(R_NOTIFY)(kind, p); if (kind != PANEL || g_busy) return;
    if (g_type && ((u64)p & 7) == 7) { u64 t; if (peek((u64)p - PUT_ON2, &t, 8) && t == g_type) { fill(p - PUT_ON2); return; } }
    if (g_panel && (p == g_panel + TILE || p == g_panel + TAB)) { if (*(int*)(g_panel + TILE) != OUTFITS || *(int*)(g_panel + TAB) != 1) g_here = 0; }
    learn(p);  // also finds the panel again if the game reloads the wheel's script
}
static struct { void* queue; u32 screen, m[6]; } g_focus = {};  // the last "tile focused" message, to send it again
static void on_post(void* queue, u32 screen, u32* m) {
    if (m[0] == FOCUSED && m[2] == CROSS) { g_focus.queue = queue; g_focus.screen = screen; memcpy(g_focus.m, m, 24); }
    game<void (*)(void*, u32, u32*)>(R_POST)(queue, screen, m);
}
static void refresh() {  // sends "tile focused" again: the wheel's script redoes its panel, with the new text
    u32 m[6]; memcpy(m, g_focus.m, 24);
    if (g_focus.queue && m[0] == FOCUSED && m[1] == OUTFITS && m[2] == CROSS) game<void (*)(void*, u32, u32*)>(R_POST)(g_focus.queue, g_focus.screen, m);
}
static u8* g_jumps = 0; static bool g_prompt_ok = false;
static u8* g_list_jump = 0;  // apart: keeping the hair loose does not need the prompt, nor the prompt this
struct Hook { u32 a; u64 to; void* mine; };  // a call of the game: where, to what, to us
static const Hook HOOKS[] = {{A_POST[0], R_POST, (void*)on_post}, {A_POST[1], R_POST, (void*)on_post}, {A_NOTIFY, R_NOTIFY, (void*)on_notify}};
static const int NH = sizeof HOOKS / sizeof *HOOKS;
static bool set_call(u32 a, u8* to) {
    u8* c = g_game + a; const long long d = to - (c + 5); DWORD old; if (d > 0x7FFFFFFFLL || d < -0x7FFFFFFFLL || !VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange((LONG*)(c + 1), (LONG)d); VirtualProtect(c, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), c, 5); return true;
}
static u8* target(u32 a) { u8 q[5]; int d; if (!peek((u64)g_game + a, q, 5) || q[0] != 0xE8) return 0; memcpy(&d, q + 1, 4); return g_game + a + 5 + d; }
static void unhook_action() { if (g_action_next && target(A_ACTION) == g_jumps + 16 * (NH + 2)) set_call(A_ACTION, (u8*)g_action_next); }
static void unhook_poll() { if (g_poll_next && target(A_POLL) == g_jumps + 16 * (NH + 3)) set_call(A_POLL, (u8*)g_poll_next); }
static void unhook_icons() { for (int i = 0; i < 2; i++) if (g_icons_next[i] && target(A_ICONS[i]) == g_jumps + 16 * (NH + i)) set_call(A_ICONS[i], (u8*)g_icons_next[i]); g_icons_ok = false; }
static void unhook() {  // give the game its calls back, except those another mod has taken since
    if (g_jumps) for (int i = 0; i < NH; i++) if (target(HOOKS[i].a) == g_jumps + 16 * i) set_call(HOOKS[i].a, g_game + HOOKS[i].to);
    unhook_poll(); unhook_action(); unhook_icons();
    g_guard = false; if (g_list_jump && target(A_LIST) == g_list_jump) set_call(A_LIST, g_game + R_LIST);
    void* now = 0; if (g_movie_next && peek((u64)g_game + R_MOVIE_SLOT, &now, 8) && now == (void*)on_movie) set_slot((void*)g_movie_next);
}
static u8* near_page() {  // room for our jumps, close enough to the game
    u8* t = 0; const u64 near_ = (u64)g_game + A_POST[0];
    for (u64 d = 0x10000; d < 0x70000000 && !t; d += 0x10000) for (int s = 0; s < 2 && !t; s++) t = (u8*)VirtualAlloc((void*)((s ? near_ + d : near_ - d) & ~0xFFFFull), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    return t;
}
static bool hook_list() {  // on failure the game ties the hair at home, as in 1.0.0
    if (g_list_jump) return false;
    static const Sig S[] = {{R_LIST_NATIVE, 0x53B60073D4E4836FULL}, {R_LIST, 0xA4F6E261C2CE5B4BULL}};
    for (const Sig& s : S) { u8 q[16]; if (!peek((u64)g_game + s.at, q, 16) || fnv(q, 16) != s.hash) { say("the game's code differs at %llX: the game can still tie the hair at home", s.at); return false; } }
    if (target(A_LIST) != g_game + R_LIST) { say("call %X already changed (another mod?): the game can still tie the hair at home", A_LIST); return false; }
    u8* t = near_page(); if (!t) { say("no memory near the game: the game can still tie the hair at home"); return false; }
    void* mine = (void*)on_list; const u8 j[6] = {0xFF, 0x25}; memcpy(t, j, 6); memcpy(t + 6, &mine, 8); FlushInstructionCache(GetCurrentProcess(), t, 16);
    if (!set_call(A_LIST, t)) { say("protected code (error %lu): the game can still tie the hair at home", GetLastError()); VirtualFree(t, 0, MEM_RELEASE); return false; }
    g_list_jump = t; return g_guard = true;
}
static bool intact(const Sig& s) {
    u8 q[16]; if (!peek((u64)g_game + s.at, q, 16)) return false; if (fnv(q, 16) == s.hash) return true;
    // Another mod may have put a jump at the start of R_POST (EatMe does): we only call it, so its jump is taken and the game's code follows
    if (s.at != R_POST || q[0] != 0xE9 || !peek((u64)g_game + R_POST_IN, q, 16) || fnv(q, 16) != 0x008C79ADE38AA6B0ULL) return false;
    say("interface messages: another mod is there first, going through it"); return true;
}
static bool hook() {
    if (g_jumps) return false;
    bool ok = true;
    for (const Sig& s : SIGS2) { if (!intact(s)) { say("the game's code differs at %llX: no prompt", s.at); ok = false; } }
    for (const Hook& h : HOOKS) if (target(h.a) != g_game + h.to) { say("call %X already changed (another mod?): no prompt", h.a); ok = false; }
    if (!ok) return false;
    u8* t = near_page(); if (!t) { say("no memory near the game: no prompt"); return false; }
    const u8 j[6] = {0xFF, 0x25}; for (int i = 0; i < NH; i++) { memcpy(t + 16 * i, j, 6); memcpy(t + 16 * i + 6, &HOOKS[i].mine, 8); }
    FlushInstructionCache(GetCurrentProcess(), t, 16 * NH); g_jumps = t;
    for (int i = 0; i < NH; i++) if (!set_call(HOOKS[i].a, t + 16 * i)) { say("protected code (error %lu): no prompt", GetLastError()); unhook(); return false; }
    return true;
}
static void hook_icons() {  // only if the player chose a button for the wheel. Another mod may already be there (truekeys): we go through it
    if (!g_jumps || (!g_wheel.key && !some(g_wheel.pad))) return;
    void* mine[2] = {(void*)on_icons<0>, (void*)on_icons<1>};
    for (int i = 0; i < 2; i++) { g_icons_next[i] = (IconsFn)target(A_ICONS[i]); if (!known(SIGS_ICONS[i]) || !g_icons_next[i]) { say("the game's code differs at %X: the prompt keeps the game's button", A_ICONS[i]); return; } }
    for (int i = 0; i < 2; i++) { u8* t = g_jumps + 16 * (NH + i); const u8 j[6] = {0xFF, 0x25}; memcpy(t, j, 6); memcpy(t + 6, &mine[i], 8); }
    FlushInstructionCache(GetCurrentProcess(), g_jumps, 16 * (NH + 2)); g_icons_ok = true;
    for (int i = 0; i < 2; i++) if (!set_call(A_ICONS[i], g_jumps + 16 * (NH + i))) { say("protected code (error %lu): the prompt keeps the game's button", GetLastError()); unhook_icons(); return; }
}
static void hook_action() {  // only when the prompt shows the player's own button
    if (!g_icons_ok) return;
    g_action_next = (ActionFn)target(A_ACTION); if (!known(SIG_ACTION) || !g_action_next) { say("the game's code differs at %X: the game's button still moves the prompt", A_ACTION); return; }
    void* mine = (void*)on_action; u8* t = g_jumps + 16 * (NH + 2); const u8 j[6] = {0xFF, 0x25}; memcpy(t, j, 6); memcpy(t + 6, &mine, 8); FlushInstructionCache(GetCurrentProcess(), t, 16);
    if (!set_call(A_ACTION, t)) say("protected code (error %lu): the game's button still moves the prompt", GetLastError());
}
static void hook_poll() {  // the same, for the animation
    if (!g_icons_ok) return;
    g_poll_next = (PollFn)target(A_POLL); if (!known(SIGS_POLL[0]) || !known(SIGS_POLL[1]) || !g_poll_next) { say("the game's code differs at %X: the prompt's picture moves with the game's button", A_POLL); return; }
    void* mine = (void*)on_poll; u8* t = g_jumps + 16 * (NH + 3); const u8 j[6] = {0xFF, 0x25}; memcpy(t, j, 6); memcpy(t + 6, &mine, 8); FlushInstructionCache(GetCurrentProcess(), t, 16);
    if (!set_call(A_POLL, t)) say("protected code (error %lu): the prompt's picture moves with the game's button", GetLastError());
}
static bool screen(u32 which) {  // is this screen visible? The game's own test, read only
    static struct { u32 h, x; u64 e; } T[1024]; u64 g, e, v, f; struct { u64 t; unsigned short n; } q; u8 b[8];
    if (!peek((u64)g_game + R_SCREENS, &g, 8) || !peek(g + 0x20, &q, 10) || !q.n || q.n > 1024 || !peek(q.t, T, 16ull * q.n)) return false;
    for (u32 i = 0; i < q.n; i++) if (T[i].h == which) {
        e = T[i].e; if (!peek(e, &v, 8) || !peek(v + 0x28, &f, 8) || f != (u64)g_game + R_VISIBLE || !peek(e + 0x34, b, 8)) return false;
        return b[6] == 2 && !b[4] && !b[5] && ((b[0] & 2) || !(b[0] & 1));
    }
    return false;
}
static bool wheel_open() { return screen(WHEEL); }
static bool in_menu() { return screen(0x4CE02008) || screen(0x01C46AD2); }  // "shop_menu" (shops, wardrobe, mirror) or "pause_menu": the player may be typing there
static ULONGLONG g_quiet = 0;  // after a press the picture gets time to move: a new text draws it again
static void choose_text(bool wheel, ULONGLONG t) {  // which text? And show it at once if it changes while the wheel is open
    const u32 who = played(); int want = 0;
    if (!blocked(who)) {
        const Hair c = hair(who);
        static u32 piece = 0; static bool ok = false; if (c.count > 0 && c.piece != piece) { piece = c.piece; ok = states(piece).has(TIED); }
        if (c.count > 0 && ok) want = c.state == TIED ? 2 : 1;
    }
    InterlockedExchange(&g_want, want);
    static ULONGLONG next = 0; static int tries = 0; if (!wheel || g_ours == want) tries = 0;
    if (wheel && g_here && g_ours != want && t >= next && t >= g_quiet && tries < 8) { tries++; next = t + 250; refresh(); }
}
static bool prompt_used(bool wheel) {  // the game's own action: keyboard and pad, with the player's bindings; not when the prompt shows another button
    return wheel && g_here && g_ours && !drawn() && vh::invoke<BOOL>(N_PRESSED, 0, DROP);
}

// ---- main loop ----
static bool ready() {
    g_game = (u8*)getGameBase(); if (!g_game) { say("game address unknown: doing nothing"); return false; }
    for (const Sig& s : SIGS) { u8 q[16]; if (!peek((u64)g_game + s.at, q, 16) || fnv(q, 16) != s.hash) { say("the game's code differs at %llX (other version, or another mod): doing nothing", s.at); return false; } }
    for (u64 n : NATIVES) if (!nativeExists(n)) { say("native %016llX missing: doing nothing", n); return false; }
    return true;
}
static SHORT (WINAPI* g_down)(int) = GetAsyncKeyState;
static void presses(bool wheel, ULONGLONG t) {  // one press, one change, whatever it came through
    static ULONGLONG last = 0; const VhPad p = pad_state();
    if (wheel && ((g_wheel.key && (g_down(g_wheel.key) & 0x8000)) || g_wheel.press || down_on(g_wheel.pad, p))) InterlockedExchange(&g_held_at, (LONG)(GetTickCount() | 1));
    bool foot = pressed(g_foot, p); const bool mine = pressed(g_wheel, p) && wheel && g_here && g_ours, prompt = prompt_used(wheel) || mine;
    if (foot && in_menu()) { foot = false; static int told = 0; if (told++ < 5) say("a menu is open: button ignored"); }
    if ((!foot && !prompt) || t - last < 400) return;
    if (mine) g_quiet = t + 180, InterlockedExchange(&g_pressed_at, (LONG)(GetTickCount() | 1));  // the prompt moves as if it were the game's button
    last = t; toggle(prompt); if (g_prompt_ok) choose_text(wheel, t);
}
static void main_loop() {
    if (!ready()) for (;;) scriptWait(60000);
    load(); hook_list(); g_prompt_ok = hook(); if (g_prompt_ok) { hook_icons(); hook_action(); hook_poll(); }
    say("ready: key %02lX, pad %04X %d %d, wheel key %02lX, wheel pad %04X %d %d, wheel prompt %s, its picture %s, untied hair at home %s, choices: tied %08X %08X, untied %08X %08X", g_foot.key, g_foot.pad.b, g_foot.pad.lt, g_foot.pad.rt,
        g_wheel.key, g_wheel.pad.b, g_wheel.pad.lt, g_wheel.pad.rt, g_prompt_ok ? "on" : "OFF", !g_icons_ok ? "the game's" : g_wheel.key && !g_picture ? "yours on the pad, the game's on the keyboard" : "yours", g_guard ? "kept" : "NOT kept", g_track[0].choice, g_track[1].choice, g_track[0].loose, g_track[1].loose);
    bool wheel = false; ULONGLONG slow = 0, look = 0, text = 0;
    for (;; scriptWait(0)) {
        const ULONGLONG t = GetTickCount64();
        if (g_prompt_ok) {
            if (t >= look) { look = t + 30; if (g_icons_ok) device(pad_state()); const bool w = wheel_open(); if (w != wheel) { wheel = w; text = 0; } }
            if (t >= text) { text = t + (wheel ? 30 : 250); choose_text(wheel, t); }
        }
        presses(wheel, t);
        if (t < slow) continue;
        slow = t + 500;
        const u32 who = played(); if (!who || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) continue;
        tell_kept(t); watch(); put_back(who, t);
    }
}

#ifndef BENCH
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID end) {
    if (r == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        char d[MAX_PATH]; GetModuleFileNameA(h, d, MAX_PATH - 32); if (char* s = strrchr(d, '\\')) s[1] = 0; else d[0] = 0;
        snprintf(g_log, MAX_PATH, "%stie_up_hair.log", d); snprintf(g_file, MAX_PATH, "%stie_up_hair_choice.txt", d); snprintf(g_cfg, MAX_PATH, "%stie_up_hair.txt", d);
        remove(g_log); SYSTEMTIME t; GetLocalTime(&t); say("==== Tie Up Hair 1.1.0, %04d-%02d-%02d ====", t.wYear, t.wMonth, t.wDay);
        settings(); if (g_wheel.key) CloseHandle(CreateThread(0, 0, early, 0, 0, 0));
        keyboardHandlerRegister(on_key); scriptRegister(h, main_loop);
    } else if (r == DLL_PROCESS_DETACH && !end) { keyboardHandlerUnregister(on_key); scriptUnregister(h); unhook(); }
    return TRUE;
}
#endif

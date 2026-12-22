// Extended Trunk Outfits: store more than 5 outfits, and more than 3 hats, masks and glasses, in your vehicle trunk (GTA VI v1.0.2.1, VISE plugin). MIT license, (c) 2026 Vausito.
//
// The trunk limit is a rule in the game's "shared" script: a capacity table, inlined in 22 places, gives outfits 5 and
// hats, masks and glasses 3 each.
// This plugin changes the script in memory once it has loaded (nothing is written to disk):
//  - each copy of the table gets its own value for outfits, and another one shared by hats, masks and glasses, set to the
//    numbers in trunk_outfits.txt;
//  - the function that stores an item in the trunk grows the save's slot array when it is shorter than the new
//    capacity (new array, copy, handed back to the script's dictionary), so saves made with 5 (or 3) slots keep working.
// It waits until the script has been in memory, unchanged, for 5 seconds before writing (writing during loading
// crashes the game), and patches again if the script is reloaded. Log: trunk_outfits.log next to the plugin.
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cstdlib>
#include "trunk_sites.h"

static char g_log[MAX_PATH];
static SRWLOCK g_lk = SRWLOCK_INIT;
static void say(const char* f, ...) {
    char b[512]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
    SYSTEMTIME t; GetLocalTime(&t);
    AcquireSRWLockExclusive(&g_lk);
    if (FILE* o = fopen(g_log, "a")) { fprintf(o, "%02d:%02d:%02d.%03d %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, b); fclose(o); }
    ReleaseSRWLockExclusive(&g_lk);
}

// In memory the script is the file as is: the instruction at code offset X is at base + 0x180 + X.
static const unsigned CODE = 0x180;
static const int NB = sizeof g_blocks / sizeof g_blocks[0];
static int g_outfits = 10, g_accessories = 10;
static const ULONG_PTR SPAN = CODE + g_blocks[NB - 1].code + g_blocks[NB - 1].len;  // bytes from the base to the last one checked

static const char ACCESSORIES_HELP[] =
    "# How many hats, how many masks and how many glasses the trunk holds (the game: 3 of each). From 3 to 30.\n";

// Reads our settings from one file. Bits returned: 1 = outfits found, 2 = accessories found, 4 = the file ends with a new line, 8 = file read.
static int read_settings(const char* f, char* other) {
    FILE* i = fopen(f, "r"); if (!i) return 0;
    char l[512]; int got = 8 | 4, v;
    while (fgets(l, sizeof l, i)) {
        if (sscanf(l, " trunk_outfits = %d", &v) == 1) { g_outfits = v; got |= 1; }
        if (sscanf(l, " trunk_accessories = %d", &v) == 1) { g_accessories = v; got |= 2; }
        if (other) sscanf(l, " settings_file = %259[^\r\n]", other);
        got = strchr(l, '\n') ? got | 4 : got & ~4;
    }
    fclose(i); return got;
}

static void load_settings(const char* dir) {
    char f[MAX_PATH], other[260] = ""; snprintf(f, sizeof f, "%strunk_outfits.txt", dir);
    if (int got = read_settings(f, other)) {
        // settings file from 1.0: add the new setting at the end, so that it can be found (the rest is left as is)
        if (!(got & 2)) if (FILE* o = fopen(f, "a")) { fprintf(o, "%s\n%strunk_accessories=%d\n", got & 4 ? "" : "\n", ACCESSORIES_HELP, g_accessories); fclose(o); }
        if (other[0]) {  // the file of a settings menu: what it holds comes first, what it does not hold is kept from ours
            bool full = other[1] == ':' || other[0] == '\\' || other[0] == '/';
            char p[MAX_PATH * 2]; snprintf(p, sizeof p, "%s%s", full ? "" : dir, other);
            int g = read_settings(p, 0);
            say("settings_file %s: %s", other, !g ? "could not be read" : g & 3 ? "used" : "holds none of our settings yet");
        }
    } else if (FILE* o = fopen(f, "w")) {
        fprintf(o, "# Extended Trunk Outfits: how many outfits the vehicle trunk holds (the game: 5). From 5 to 200.\n"
                   "# Restart the game after changing it. Lowering it deletes nothing: extra outfits stay in\n"
                   "# your save but are hidden until you raise it again.\n"
                   "trunk_outfits=10\n\n%strunk_accessories=10\n", ACCESSORIES_HELP);
        fclose(o);
    }
    if (g_outfits < 5) g_outfits = 5;
    if (g_outfits > 200) g_outfits = 200;
    if (g_accessories < 3) g_accessories = 3;
    if (g_accessories > 30) g_accessories = 30;
}

// Copies memory without ever raising an exception: false if any byte is not readable. A plain read under __try is not
// enough here: LMB and VODKA log every access violation before __except sees it (1.0.0 flooded their logs that way).
static bool peek(const void* src, void* dst, size_t n) {
    SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), src, dst, n, &got) && got == n;
}

static unsigned long long fnv(const unsigned char* p, unsigned n) {
    unsigned long long x = 0xcbf29ce484222325ULL;
    for (unsigned i = 0; i < n; i++) x = (x ^ p[i]) * 0x100000001b3ULL;
    return x;
}
static bool is_original(const unsigned char* p, int s) { return fnv(p, g_blocks[s].len) == g_blocks[s].hash; }
static bool is_patched(const unsigned char* p, int s) {
    const Block& b = g_blocks[s];
    for (unsigned i = 0; i < b.count; i++) if (p[g_patches[b.first + i].pos] != g_patches[b.first + i].val) return false;
    return (b.n < 0 || p[b.n] == g_enc_u8[g_outfits]) && (b.a < 0 || p[b.a] == g_enc_u8[g_accessories]);
}

// 0 = not this script; 1 = original; 2 = patched; 3 = mixed
static int state(unsigned char* base) {
    int o = 0, c = 0;
    for (int s = 0; s < NB; s++) {
        unsigned char p[256];
        if (g_blocks[s].len > sizeof p || !peek(base + CODE + g_blocks[s].code, p, g_blocks[s].len)) return 0;
        bool io = is_original(p, s), ip = is_patched(p, s);  // both at once: only the count byte differs, and it is 10
        if (!io && !ip) return 0;
        if (io && !ip) o++; else if (ip && !io) c++;
    }
    return c == 0 ? 1 : o == 0 ? 2 : 3;
}

static void patch(unsigned char* base, DWORD t0) {
    __try {
        for (int s = 0; s < NB; s++) {
            unsigned char* p = base + CODE + g_blocks[s].code;
            const Block& b = g_blocks[s];
            for (unsigned i = 0; i < b.count; i++) p[g_patches[b.first + i].pos] = g_patches[b.first + i].val;
            if (b.n >= 0) p[b.n] = g_enc_u8[g_outfits];
            if (b.a >= 0) p[b.a] = g_enc_u8[g_accessories];
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { say("could not write at %p", base); return; }
    say("shared script patched at %p (%lu ms after start): %s, trunk holds %d outfits, %d hats, %d masks, %d glasses", base, GetTickCount() - t0,
        state(base) == 2 ? "checked OK" : "UNEXPECTED, read back differs", g_outfits, g_accessories, g_accessories, g_accessories);
}

// Goes through the whole memory once. A place is only looked at when everything from it to the last byte we check is
// committed, readable and not a guard page (a script can span several neighbouring regions). Reading past the end of a
// region is what 1.0.0 did wrong: access violations, and it used up the stack guard pages of other threads.
struct Found { unsigned char *original, *other; int originals, others; };
static Found search() {
    Found r = {}; MEMORY_BASIC_INFORMATION m; const ULONG_PTR step = 0x100000; const DWORD readable =
        PAGE_READWRITE | PAGE_EXECUTE_READWRITE | PAGE_READONLY | PAGE_EXECUTE_READ | PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY;
    ULONG_PTR a = 0, end = 0, next = 0; unsigned regions = 0;  // [.., end) = readable run so far, next = next place in it
    while (VirtualQuery((void*)a, &m, sizeof m) == sizeof m) {
        ULONG_PTR b = (ULONG_PTR)m.BaseAddress, e = b + m.RegionSize;
        if (e <= a) break;
        if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && (m.Protect & readable) && !(m.Protect & PAGE_GUARD)) {
            if (b != end) next = (b + step - 1) & ~(step - 1);  // a new run starts here
            end = e;
            for (; next + SPAN <= end; next += step) {
                int x = state((unsigned char*)next);
                if (x == 1) { r.originals++; r.original = (unsigned char*)next; }
                else if (x) { r.others++; r.other = (unsigned char*)next; }
            }
        }
        a = e;
        if (++regions % 4096 == 0) Sleep(1);  // let the game's own memory calls through
    }
    return r;
}

// Watches a few known places (cheap) and searches the whole memory only when needed:
//  - script not found: every 5 s, then every 30 s after 5 minutes;
//  - script found: once a minute, in case the game loads a new copy elsewhere while the old one stays in memory.
// Writing WHILE the game loads the script crashes it, so a copy must stay original for 5 s before it is patched.
struct Place { unsigned char* at; int st; DWORD since; bool told; };
static DWORD WINAPI worker(LPVOID) {
    const DWORD t0 = GetTickCount();
    Place p[8] = {{(unsigned char*)0x230A000000ULL}};  // where the script usually loads
    int n = 1; DWORD lastSearch = t0 - 5000, lostAt = t0; bool present = false, ever = false, told = false;
    for (;;) {
        DWORD now = GetTickCount(); bool here = false, waiting = false;
        for (int i = 0; i < n; i++) {
            int st = state(p[i].at);
            if (st != p[i].st) {
                p[i].st = st; p[i].since = now; p[i].told = false;
                if (st == 1) say("original script found at %p, patching in 5 s", p[i].at);
            } else if (st == 1 && now - p[i].since >= 5000) {
                patch(p[i].at, t0); p[i].st = state(p[i].at); p[i].since = now;
            } else if (st == 3 && !p[i].told && now - p[i].since >= 10000) {
                p[i].told = true; say("script at %p is partly changed (another mod?): not touching it", p[i].at);
            }
            if (p[i].st) here = true;
            if (p[i].st == 1) waiting = true;
        }
        if (present && !here) lostAt = now;
        present = here; if (here) ever = true;
        DWORD every = present ? 60000 : now - lostAt < 300000 ? 5000 : 30000;
        if (!waiting && now - lastSearch >= every) {
            Found f = search(); lastSearch = GetTickCount();
            // more than one original copy: cannot tell which one the game uses, so wait for the next search
            unsigned char* a = f.originals == 1 ? f.original : !present && !f.originals && f.others == 1 ? f.other : 0;
            for (int i = 0; i < n; i++) if (p[i].at == a) a = 0;  // already watched
            if (a) {
                int i = n; if (n < 8) n++; else for (i = 1; i < 7 && p[i].st; i++) {}  // full: reuse a place left empty
                p[i] = {a};
                continue;
            }
        }
        if (!ever && !told && now - t0 > 180000) { told = true; say("script not found after 3 minutes (not in a save yet, or other game version)"); }
        Sleep(waiting ? 20 : 250);
    }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, g_log, MAX_PATH);
        char* s = strrchr(g_log, '\\'); if (s) s[1] = 0;
        char dir[MAX_PATH]; strcpy(dir, g_log); strcat(g_log, "trunk_outfits.log");
        load_settings(dir);
        say("Extended Trunk Outfits 1.1.0 loaded: trunk holds %d outfits, %d of each accessory (%d script blocks)", g_outfits, g_accessories, NB);
        CloseHandle(CreateThread(0, 0, worker, 0, 0, 0));
    }
    return TRUE;
}

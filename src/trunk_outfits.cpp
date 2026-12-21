// Extended Trunk Outfits: store more than 5 outfits in your vehicle trunk (GTA VI v1.0.2.1, VISE plugin). MIT license, (c) 2026 Vausito.
//
// The trunk limit is a rule in the game's "shared" script: a capacity table, inlined in 22 places, gives outfits 5.
// This plugin changes the script in memory once it has loaded (nothing is written to disk):
//  - each copy of the table gets its own value for outfits, set to the number in trunk_outfits.txt;
//  - the function that stores an outfit in the trunk grows the save's slot array when it is shorter than the new
//    capacity (new array, copy, handed back to the script's dictionary), so saves made with 5 slots keep working.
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
static int g_outfits = 10;

static void load_settings(const char* dir) {
    char f[MAX_PATH]; snprintf(f, sizeof f, "%strunk_outfits.txt", dir);
    if (FILE* i = fopen(f, "r")) {
        char l[256];
        while (fgets(l, sizeof l, i)) { int v; if (sscanf(l, " trunk_outfits = %d", &v) == 1) g_outfits = v; }
        fclose(i);
    } else if (FILE* o = fopen(f, "w")) {
        fprintf(o, "# Extended Trunk Outfits: how many outfits the vehicle trunk holds (the game: 5). From 5 to 200.\n"
                   "# Restart the game after changing it. Lowering it deletes nothing: extra outfits stay in\n"
                   "# your save but are hidden until you raise it again.\n"
                   "trunk_outfits=10\n");
        fclose(o);
    }
    if (g_outfits < 5) g_outfits = 5;
    if (g_outfits > 200) g_outfits = 200;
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
    return b.n < 0 || p[b.n] == g_enc_u8[g_outfits];
}

// 0 = not this script; 1 = original; 2 = patched; 3 = mixed
static int state(unsigned char* base) {
    int o = 0, c = 0, both = 0;  // both: a block that is the same patched and original (count byte only, at 10)
    __try {
        for (int s = 0; s < NB; s++) {
            unsigned char* p = base + CODE + g_blocks[s].code;
            bool io = is_original(p, s), ip = is_patched(p, s);
            if (io && ip) both++; else if (io) o++; else if (ip) c++; else return 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return c == 0 ? 1 : o == 0 ? 2 : 3;
}

static unsigned char* search(int* e) {
    unsigned char* a = 0; unsigned char* res = 0; int n = 0; MEMORY_BASIC_INFORMATION m;
    const ULONG_PTR step = 0x100000;
    while (VirtualQuery(a, &m, sizeof m) == sizeof m) {
        if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && (m.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) && !(m.Protect & PAGE_GUARD)) {
            unsigned char* end = (unsigned char*)m.BaseAddress + m.RegionSize;
            for (unsigned char* b = (unsigned char*)(((ULONG_PTR)m.BaseAddress + step - 1) & ~(step - 1)); b < end; b += step) {
                int x = state(b); if (x) { n++; res = b; *e = x; }
            }
        }
        unsigned char* nx = (unsigned char*)m.BaseAddress + m.RegionSize; if (nx <= a) break; a = nx;
    }
    return n == 1 ? res : 0;
}

static bool original_at(unsigned char* b) {
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery(b, &m, sizeof m) != sizeof m || m.State != MEM_COMMIT) return false;
    if (VirtualQuery(b + CODE + g_blocks[NB - 1].code + g_blocks[NB - 1].len, &m, sizeof m) != sizeof m || m.State != MEM_COMMIT) return false;
    return state(b) == 1;
}

static void patch(unsigned char* base, DWORD t0) {
    __try {
        for (int s = 0; s < NB; s++) {
            unsigned char* p = base + CODE + g_blocks[s].code;
            const Block& b = g_blocks[s];
            for (unsigned i = 0; i < b.count; i++) p[g_patches[b.first + i].pos] = g_patches[b.first + i].val;
            if (b.n >= 0) p[b.n] = g_enc_u8[g_outfits];
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { say("could not write at %p", base); return; }
    say("shared script patched at %p (%lu ms after start): %s, trunk holds %d outfits", base, GetTickCount() - t0,
        state(base) == 2 ? "checked OK" : "UNEXPECTED, read back differs", g_outfits);
}

static DWORD WINAPI worker(LPVOID) {
    DWORD t0 = GetTickCount(), last = 0, since = 0;
    unsigned char* usual = (unsigned char*)0x230A000000ULL;  // where the shared script usually loads
    unsigned char* target = 0; bool warned = false;
    for (;;) {
        unsigned char* found = 0;
        if (original_at(target ? target : usual)) found = target ? target : usual;
        else if (GetTickCount() - last > 1000) {
            last = GetTickCount();
            int e = 0; unsigned char* b = search(&e);
            if (b && e == 1) found = b;
            if (b && e == 3 && !warned) { warned = true; say("shared script at %p is partly changed (another mod?): not touching it", b); }
        }
        if (found) {
            if (found != target) { target = found; since = GetTickCount(); say("original shared script found at %p: patching in 5 s", found); }
            else if (GetTickCount() - since >= 5000) { patch(target, t0); since = GetTickCount(); }
        } else if (target && state(target) != 1) {
            since = GetTickCount();
        }
        if (!target && !warned && GetTickCount() - t0 > 180000) { warned = true; say("no matching shared script after 3 minutes (other game version?)"); }
        Sleep(20);
    }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, g_log, MAX_PATH);
        char* s = strrchr(g_log, '\\'); if (s) s[1] = 0;
        char dir[MAX_PATH]; strcpy(dir, g_log); strcat(g_log, "trunk_outfits.log");
        load_settings(dir);
        say("Extended Trunk Outfits 1.0.0 loaded: trunk holds %d outfits (%d script blocks)", g_outfits, NB);
        CloseHandle(CreateThread(0, 0, worker, 0, 0, 0));
    }
    return TRUE;
}

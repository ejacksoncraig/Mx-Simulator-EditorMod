/* opengl32.dll proxy: the game loads this from its own folder, and every GL call is forwarded to the real
   opengl32.dll. If opengl32_mxs.dll sits next to it (MXS Shaders, renamed), that is loaded instead of
   System32's, so both mods run.

   The real opengl32 is loaded at the first GL call (mx_load_real, reached through mx_lazy in stubs_masm.asm), not
   inside DllMain: loading a DLL while the loader lock is held is what Microsoft says never to do.

   Nothing here touches mx.exe's code: the game calls these exports like any GL driver (it hashes its own code). */
#include "mod.h"
#include "protocol.h"
#include "exports_gen.h"

#include <stdio.h>

void *real_table[MXMOD_EXPORT_COUNT]; /* used by the jump stubs in stubs_masm.asm; mx_lazy until loaded */
void mx_lazy(void);                   /* stubs_masm.asm */

typedef BOOL(WINAPI *swap_fn)(HDC);
typedef void(WINAPI *clear_fn)(unsigned int);
static swap_fn real_wglSwapBuffers;
static clear_fn real_glClear;
static HMODULE g_real;
static wchar_t g_real_path[MAX_PATH];
static HMODULE g_self;
static INIT_ONCE g_load_once = INIT_ONCE_STATIC_INIT;

static int export_index(const char *name)
{
    for (int i = 0; i < MXMOD_EXPORT_COUNT; i++)
        if (strcmp(mxmod_export_names[i], name) == 0)
            return i;
    return -1;
}

static char g_chain_note[160]; /* why opengl32_mxs.dll wasn't used, or what it lacked; logged at the first frame */

static HMODULE load_system(wchar_t *path)
{
    UINT len = GetSystemDirectoryW(path, MAX_PATH);
    if (len == 0 || len > MAX_PATH - 20)
        return NULL;
    wcscat_s(path, MAX_PATH, L"\\opengl32.dll");
    return LoadLibraryW(path);
}

/* Whether a DLL file is a copy of this mod: it exports "mxmod_version". Mapped as an image resource, so a copy's
   DllMain never runs, and the export table is read rather than the bytes searched: another mod that looks for ours
   (DEVELOPERS.md) has the name in it as a string, not as an export. A file that can't be mapped counts as not ours. */
static int is_this_mod(const wchar_t *path)
{
    HMODULE h = LoadLibraryExW(path, NULL, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!h)
        return 0;
    const BYTE *base = (const BYTE *)((ULONG_PTR)h & ~(ULONG_PTR)3); /* the low bits mark a resource mapping */
    int found = 0;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
    if (dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew > 0 && dos->e_lfanew < 4096) {
        const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(base + dos->e_lfanew);
        DWORD size = nt->OptionalHeader.SizeOfImage;
        const IMAGE_DATA_DIRECTORY *d = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        if (nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
            d->VirtualAddress && d->VirtualAddress < size && size - d->VirtualAddress >= sizeof(IMAGE_EXPORT_DIRECTORY)) {
            const IMAGE_EXPORT_DIRECTORY *e = (const IMAGE_EXPORT_DIRECTORY *)(base + d->VirtualAddress);
            if (e->AddressOfNames < size && (size - e->AddressOfNames) / sizeof(DWORD) >= e->NumberOfNames) {
                const DWORD *names = (const DWORD *)(base + e->AddressOfNames);
                static const char want[] = "mxmod_version";
                for (DWORD i = 0; i < e->NumberOfNames && !found; i++)
                    found = names[i] < size && size - names[i] >= sizeof want &&
                            memcmp(base + names[i], want, sizeof want) == 0;
            }
        }
    }
    FreeLibrary(h);
    return found;
}

static HMODULE load_real(HMODULE self)
{
    /* opengl32_mxs.dll next to us first (chained mod), else the system one by full path. */
    wchar_t dir[MAX_PATH];
    DWORD n = GetModuleFileNameW(self, dir, MAX_PATH);
    if (n && n < MAX_PATH) {
        wchar_t *slash = wcsrchr(dir, L'\\');
        if (slash) {
            slash[1] = 0;
            wcscpy_s(g_real_path, MAX_PATH, dir);
            wcscat_s(g_real_path, MAX_PATH, L"opengl32_mxs.dll");
            if (GetFileAttributesW(g_real_path) != INVALID_FILE_ATTRIBUTES) {
                /* A copy of this mod under that name would forward every call to itself and hang at the first one. */
                HMODULE m = is_this_mod(g_real_path) ? NULL : LoadLibraryW(g_real_path);
                if (!m && is_this_mod(g_real_path)) {
                    snprintf(g_chain_note, sizeof g_chain_note,
                             "opengl32_mxs.dll is a copy of this mod, not another GL mod, so it isn't loaded");
                } else if (m) {
                    return m;
                } else {
                    snprintf(g_chain_note, sizeof g_chain_note,
                             "opengl32_mxs.dll is there but wouldn't load (error %lu), so that mod is off", GetLastError());
                }
            }
        }
    }
    return load_system(g_real_path);
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_DETACH && reserved == NULL) {
        ingame_stop();     /* unloaded while the game runs on: give it its own code back. At exit there's no need. */
        tripwire_disarm(); /* its import entries point into this DLL, which is going away */
    }
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(self);
    tripwire_arm(0); /* first, before the game can send anything: every session, editor or not */
    g_self = self;
    for (int i = 0; i < MXMOD_EXPORT_COUNT; i++)
        real_table[i] = (void *)mx_lazy; /* the first call to any export loads the real opengl32 */
    mod_on_attach();
    return TRUE;
}

static BOOL CALLBACK load_once(PINIT_ONCE once, PVOID param, PVOID *context)
{
    (void)once, (void)param, (void)context;
    g_real = load_real(g_self);
    if (!g_real) {
        /* No GL at all: the game can't run. Say so rather than crash on a null call. */
        MessageBoxA(NULL, "The MX Simulator Tools editor mod couldn't load the real opengl32.dll, so the game can't start.",
                    "MX Simulator Tools", MB_OK | MB_ICONERROR | MB_SYSTEMMODAL);
        ExitProcess(1);
    }
    void *found[MXMOD_EXPORT_COUNT];
    HMODULE system = NULL;
    wchar_t system_path[MAX_PATH];
    int missing = 0;
    for (int i = 0; i < MXMOD_EXPORT_COUNT; i++) {
        found[i] = (void *)GetProcAddress(g_real, mxmod_export_names[i]);
        if (!found[i]) {
            /* A chained mod that doesn't export everything: that call goes to System32's opengl32 instead of to
               address 0 (a crash the first time the game or a driver calls it). */
            if (!system)
                system = load_system(system_path);
            found[i] = system && system != g_real ? (void *)GetProcAddress(system, mxmod_export_names[i]) : NULL;
            missing++;
        }
    }
    if (missing && !g_chain_note[0])
        snprintf(g_chain_note, sizeof g_chain_note, "%d GL functions weren't in %ls, so they go to System32's opengl32",
                 missing, g_real_path);
    int s = export_index("wglSwapBuffers"), c = export_index("glClear");
    real_wglSwapBuffers = s >= 0 ? (swap_fn)found[s] : NULL;
    real_glClear = c >= 0 ? (clear_fn)found[c] : NULL;
    for (int i = 0; i < MXMOD_EXPORT_COUNT; i++)
        real_table[i] = found[i]; /* each entry goes from mx_lazy to its final value in one pointer write */
    return TRUE;
}

/* Called from mx_lazy (any thread) and the two hooks. Loads once; other threads wait until it's done. */
void mx_load_real(void) { InitOnceExecuteOnce(&g_load_once, load_once, NULL, NULL); }

const wchar_t *mx_real_gl_path(void) { return g_real_path; }
const char *mx_chain_note(void) { return g_chain_note; }

BOOL WINAPI hook_wglSwapBuffers(HDC dc)
{
    mx_load_real();
    mod_on_frame();
    return real_wglSwapBuffers ? real_wglSwapBuffers(dc) : FALSE;
}

void WINAPI hook_glClear(unsigned int mask)
{
    mx_load_real();
    mod_on_clear();
    if (real_glClear)
        real_glClear(mask);
}

const char *mxmod_version(void) { return MXMOD_VERSION; }

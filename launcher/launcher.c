/* MX Simulator Editor: the editor mod's setup and launcher, one exe.

   The mod never goes into the game's own folder, so online play is never touched. Instead it gets its own folder,
   %LOCALAPPDATA%\MX Simulator Editor, holding a copy of mx.exe with the mod beside it as opengl32.dll. Windows loads
   opengl32.dll from the exe's folder, so only that copy loads the mod. The game finds its files in %LOCALAPPDATA%\MX
   Simulator, then in the folder named by MX_HOME, then beside the exe (1684 0x8a1a0), so the copy is started with
   MX_HOME set to the real game folder and finds the .saf packs there.

   Run from anywhere else (a download): installs, per user, no admin. Copies itself and the mod (a resource in this
   exe) into the folder, adds the Start Menu and desktop shortcuts and an entry in Windows' installed apps.
   Run from its folder (the shortcut): brings the copy up to date with the game (mx.exe, another GL mod such as MXS
   Remastered as opengl32_mxs.dll, that mod's settings and folders) and starts it with --editor.
   --uninstall (Windows' installed apps): removes the folder, the shortcuts and the entry. The game is never changed.
   Join links on the server list use the game's own mxsimulator: handler, registered to the real mx.exe by full path;
   this never touches it, so they always open the game without the mod. */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "../src/protocol.h"

#define APP_NAME L"MX Simulator Editor"
#define DIR_NAME L"MX Simulator Editor"
#define EXE_NAME L"MX Simulator Editor.exe"
#define INI_NAME L"editor.ini"
#define UNINSTALL_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MXToolsEditorMod"
#define IDR_MODDLL 101
#define MARKER "MXMOD_PRETEND_UNARMED" /* only this mod's DLL has it (install.bat checks the same) */
#define P (MAX_PATH * 2)

static void say(UINT icon, const wchar_t *fmt, ...)
{
    wchar_t text[2048];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(text, 2048, _TRUNCATE, fmt, ap);
    va_end(ap);
    MessageBoxW(NULL, text, APP_NAME, MB_OK | icon);
}

static int is_file(const wchar_t *p)
{
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int exists(const wchar_t *p)
{
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

static void join(wchar_t *out, const wchar_t *dir, const wchar_t *name)
{
    swprintf(out, P, L"%ls\\%ls", dir, name);
}

static int editor_dir(wchar_t *out)
{
    wchar_t local[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, local)))
        return 0;
    join(out, local, DIR_NAME);
    return 1;
}

static void own_path(wchar_t *exe, wchar_t *dir)
{
    GetModuleFileNameW(NULL, exe, P);
    wcscpy_s(dir, P, exe);
    wchar_t *slash = wcsrchr(dir, L'\\');
    if (slash)
        *slash = 0;
}

/* The file holds this mod's marker. */
static int is_our_dll(const wchar_t *path)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    DWORD size = GetFileSize(h, NULL), got = 0;
    int found = 0;
    char *buf = size != INVALID_FILE_SIZE && size < (64u << 20) ? malloc(size) : NULL;
    if (buf && ReadFile(h, buf, size, &got, NULL) && got == size) {
        size_t m = sizeof MARKER - 1;
        for (DWORD i = 0; i + m <= size && !found; i++)
            found = memcmp(buf + i, MARKER, m) == 0;
    }
    free(buf);
    CloseHandle(h);
    return found;
}

/* ── finding the game ── */

static int game_ok(const wchar_t *dir)
{
    wchar_t exe[P];
    join(exe, dir, L"mx.exe");
    return dir[0] && is_file(exe);
}

/* The folder of the uninstaller MX Simulator's own installer registered (as install.bat reads it). */
static int game_from_registry(HKEY root, const wchar_t *key, wchar_t *out)
{
    wchar_t value[P];
    DWORD size = sizeof value;
    if (RegGetValueW(root, key, L"UninstallString", RRF_RT_REG_SZ, NULL, value, &size) != ERROR_SUCCESS)
        return 0;
    wchar_t *s = value;
    if (*s == L'"')
        s++;
    wchar_t *end = wcschr(s, L'"');
    if (end)
        *end = 0;
    wchar_t *slash = wcsrchr(s, L'\\');
    if (!slash)
        return 0;
    *slash = 0;
    wcscpy_s(out, P, s);
    return game_ok(out);
}

/* The folder of the mx.exe that the game's join links open (its mxsimulator: handler, "<folder>\mx.exe" --connect
   "%1"): if join links work for a player, this finds the game. */
static int game_from_join_links(wchar_t *out)
{
    static const wchar_t *const KEYS[] = {L"Software\\Classes\\mxsimulator\\shell\\open\\command",
                                          L"mxsimulator\\shell\\open\\command"};
    const HKEY roots[] = {HKEY_CURRENT_USER, HKEY_CLASSES_ROOT};
    for (int k = 0; k < 2; k++) {
        wchar_t value[P];
        DWORD size = sizeof value;
        if (RegGetValueW(roots[k], KEYS[k], NULL, RRF_RT_REG_SZ, NULL, value, &size) != ERROR_SUCCESS)
            continue;
        wchar_t *s = value;
        if (*s == L'"')
            s++;
        wchar_t *end = wcsstr(s, L"mx.exe");
        if (!end)
            end = wcsstr(s, L"MX.EXE");
        if (!end || end == s || (end[-1] != L'\\' && end[-1] != L'/'))
            continue;
        end[-1] = 0;
        wcscpy_s(out, P, s);
        if (game_ok(out))
            return 1;
    }
    return 0;
}

static int pick_folder(wchar_t *out)
{
    IFileOpenDialog *d = NULL;
    int ok = 0;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d)))
        return 0;
    DWORD opts = 0;
    IFileOpenDialog_GetOptions(d, &opts);
    IFileOpenDialog_SetOptions(d, opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    IFileOpenDialog_SetTitle(d, L"Choose the folder MX Simulator is installed in (the one with mx.exe)");
    if (SUCCEEDED(IFileOpenDialog_Show(d, NULL))) {
        IShellItem *item = NULL;
        if (SUCCEEDED(IFileOpenDialog_GetResult(d, &item))) {
            wchar_t *path = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path))) {
                wcscpy_s(out, P, path);
                CoTaskMemFree(path);
                ok = 1;
            }
            IShellItem_Release(item);
        }
    }
    IFileOpenDialog_Release(d);
    return ok;
}

static int find_game(wchar_t *out)
{
    static const wchar_t *const KEYS[] = {
        L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MX Simulator",
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MX Simulator",
    };
    for (int k = 0; k < 2; k++)
        if (game_from_registry(HKEY_LOCAL_MACHINE, KEYS[k], out))
            return 1;
    if (game_from_registry(HKEY_CURRENT_USER, KEYS[1], out))
        return 1;
    if (game_from_join_links(out))
        return 1;
    wchar_t pf[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILESX86, NULL, 0, pf))) {
        join(out, pf, L"MX Simulator");
        if (game_ok(out))
            return 1;
    }
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, 0, pf))) {
        join(out, pf, L"MX Simulator");
        if (game_ok(out))
            return 1;
    }
    for (;;) {
        say(MB_ICONINFORMATION,
            L"MX Simulator wasn't found in the usual places, so please show the setup where it is.\n\n"
            L"To find it: right-click your MX Simulator shortcut and choose \"Open file location\". The folder that "
            L"opens (the one with mx.exe in it) is the one to choose on the next screen.");
        if (!pick_folder(out)) {
            say(MB_ICONINFORMATION, L"Nothing was installed. Run the setup again whenever you're ready.");
            return 0;
        }
        if (game_ok(out))
            return 1;
        say(MB_ICONWARNING, L"There's no mx.exe in\n%ls", out);
    }
}

/* ── keeping the copy up to date ── */

/* Same size and last write time: CopyFile keeps the time, so a copy that matches is the same file. */
static int same_file(const wchar_t *a, const wchar_t *b)
{
    WIN32_FILE_ATTRIBUTE_DATA x, y;
    if (!GetFileAttributesExW(a, GetFileExInfoStandard, &x) || !GetFileAttributesExW(b, GetFileExInfoStandard, &y))
        return 0;
    return x.nFileSizeLow == y.nFileSizeLow && x.nFileSizeHigh == y.nFileSizeHigh &&
           CompareFileTime(&x.ftLastWriteTime, &y.ftLastWriteTime) == 0;
}

static int copy_if_changed(const wchar_t *from, const wchar_t *to)
{
    if (same_file(from, to))
        return 1;
    return CopyFileW(from, to, FALSE) != 0;
}

/* A junction (no admin needed) from `link` to the folder `target`, as `mklink /J`. */
static int make_junction(const wchar_t *link, const wchar_t *target)
{
    wchar_t cmd[P * 2 + 64];
    swprintf(cmd, P * 2 + 64, L"cmd.exe /c mklink /J \"%ls\" \"%ls\"", link, target);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
        return 0;
    WaitForSingleObject(pi.hProcess, 10000);
    CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    return exists(link);
}

static int ends_with(const wchar_t *s, const wchar_t *tail)
{
    size_t n = wcslen(s), m = wcslen(tail);
    return n >= m && _wcsicmp(s + n - m, tail) == 0;
}

/* The copy brought up to date: mx.exe when the game's changed, the game's other GL mod (if any) as
   opengl32_mxs.dll, and that mod's own files: settings files the first time (after that the editor copy keeps its
   own), folders as junctions. The .saf packs aren't copied: MX_HOME finds them. */
static const wchar_t *sync(const wchar_t *game, const wchar_t *dir)
{
    wchar_t from[P], to[P];
    join(from, game, L"mx.exe"), join(to, dir, L"mx.exe");
    if (!copy_if_changed(from, to))
        return L"mx.exe couldn't be copied from the game (is the editor still running?).";

    /* The other GL mod: opengl32_mxs.dll in the game folder (left by the old install.bat), else a game opengl32.dll
       that isn't this mod. */
    wchar_t mxs[P], gl[P];
    join(mxs, game, L"opengl32_mxs.dll"), join(gl, game, L"opengl32.dll");
    const wchar_t *other = is_file(mxs) && !is_our_dll(mxs) ? mxs : is_file(gl) && !is_our_dll(gl) ? gl : NULL;
    join(to, dir, L"opengl32_mxs.dll");
    if (other)
        copy_if_changed(other, to);
    else if (is_file(to))
        DeleteFileW(to); /* removed from the game: off here too */

    wchar_t pattern[P];
    join(pattern, game, L"*");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const wchar_t *n = fd.cFileName;
            if (!wcscmp(n, L".") || !wcscmp(n, L".."))
                continue;
            join(from, game, n), join(to, dir, n);
            if (exists(to))
                continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                make_junction(to, from);
            else if (!ends_with(n, L".exe") && !ends_with(n, L".dll") && !ends_with(n, L".saf") && !ends_with(n, L".log"))
                CopyFileW(from, to, TRUE);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return NULL;
}

static int launch(const wchar_t *game, const wchar_t *dir, const wchar_t *extra)
{
    wchar_t exe[P], cmd[P * 2];
    join(exe, dir, L"mx.exe");
    swprintf(cmd, P * 2, L"\"%ls\" --editor%ls%ls", exe, extra && *extra ? L" " : L"", extra ? extra : L"");
    SetEnvironmentVariableW(L"MX_HOME", game);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) {
        say(MB_ICONERROR, L"The editor couldn't be started (error %lu).", GetLastError());
        return 0;
    }
    CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    return 1;
}

/* ── installing ── */

static int write_mod(const wchar_t *path)
{
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_MODDLL), (LPCWSTR)RT_RCDATA);
    HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
    const void *data = g ? LockResource(g) : NULL;
    DWORD size = r ? SizeofResource(NULL, r) : 0, put = 0;
    if (!data || !size)
        return 0;
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    int ok = WriteFile(h, data, size, &put, NULL) && put == size;
    ok &= CloseHandle(h) != 0;
    return ok;
}

static int shortcut(int csidl, const wchar_t *exe, const wchar_t *dir)
{
    wchar_t folder[MAX_PATH], lnk[P];
    if (FAILED(SHGetFolderPathW(NULL, csidl, NULL, 0, folder)))
        return 0;
    swprintf(lnk, P, L"%ls\\%ls.lnk", folder, APP_NAME);
    if (!exe) /* remove */
        return DeleteFileW(lnk) || !exists(lnk);
    IShellLinkW *link = NULL;
    IPersistFile *file = NULL;
    int ok = 0;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link)))
        return 0;
    IShellLinkW_SetPath(link, exe);
    IShellLinkW_SetWorkingDirectory(link, dir);
    IShellLinkW_SetIconLocation(link, exe, 0); /* this exe's own icon (launcher\editor.ico), not the game's */
    IShellLinkW_SetDescription(link, L"MX Simulator's track editor with the MX Simulator Tools editor mod (offline only)");
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        ok = SUCCEEDED(IPersistFile_Save(file, lnk, TRUE));
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(link);
    return ok;
}

static void set_str(HKEY k, const wchar_t *name, const wchar_t *value)
{
    RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)value, (DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
}

static void set_dword(HKEY k, const wchar_t *name, DWORD value)
{
    RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE *)&value, sizeof value);
}

static void register_uninstall(const wchar_t *exe, const wchar_t *dir)
{
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, UNINSTALL_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS)
        return;
    wchar_t cmd[P + 32], version[32];
    swprintf(cmd, P + 32, L"\"%ls\" --uninstall", exe);
    swprintf(version, 32, L"%hs", MXMOD_VERSION);
    set_str(k, L"DisplayName", L"MX Simulator Editor (MX Simulator Tools editor mod)");
    set_str(k, L"DisplayVersion", version);
    set_str(k, L"UninstallString", cmd);
    set_str(k, L"InstallLocation", dir);
    set_str(k, L"DisplayIcon", exe);
    set_dword(k, L"NoModify", 1);
    set_dword(k, L"NoRepair", 1);
    set_dword(k, L"EstimatedSize", 12 * 1024);
    RegCloseKey(k);
}

/* The editor copy is running: its mx.exe can't be opened for writing. */
static int editor_running(const wchar_t *dir)
{
    wchar_t exe[P];
    join(exe, dir, L"mx.exe");
    if (!is_file(exe))
        return 0;
    HANDLE h = CreateFileW(exe, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_SHARING_VIOLATION;
    CloseHandle(h);
    return 0;
}

static int install(const wchar_t *self, const wchar_t *dir)
{
    wchar_t game[P], path[P], exe[P];
    if (editor_running(dir)) {
        say(MB_ICONWARNING, L"Close the MX Simulator editor first, then run this again.");
        return 1;
    }
    if (!find_game(game))
        return 1;
    if (!CreateDirectoryW(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        say(MB_ICONERROR, L"The folder\n%ls\ncouldn't be made.", dir);
        return 1;
    }
    join(exe, dir, EXE_NAME);
    join(path, dir, L"opengl32.dll");
    if ((_wcsicmp(self, exe) != 0 && !CopyFileW(self, exe, FALSE)) || !write_mod(path)) {
        say(MB_ICONERROR, L"The files couldn't be written into\n%ls", dir);
        return 1;
    }
    join(path, dir, INI_NAME);
    WritePrivateProfileStringW(L"game", L"path", game, path);
    const wchar_t *why = sync(game, dir);
    if (why) {
        say(MB_ICONERROR, L"%ls", why);
        return 1;
    }
    shortcut(CSIDL_PROGRAMS, exe, dir);
    shortcut(CSIDL_DESKTOPDIRECTORY, exe, dir);
    register_uninstall(exe, dir);

    wchar_t note[512] = L"";
    join(path, game, L"opengl32.dll");
    if (is_file(path) && is_our_dll(path))
        wcscpy_s(note, 512, L"\n\nAn older install of the mod is still in the game's own folder, and it blocks online play "
                            L"there. Run that version's uninstall.bat once to take it out; this one doesn't need it.");
    wchar_t text[1536];
    swprintf(text, 1536,
             L"Installed the editor mod %hs.\n\nStart the editor with the \"MX Simulator Editor\" shortcut (Start menu and "
             L"desktop). Your normal MX Simulator shortcut stays as it was, for online play.%ls\n\nStart the editor now?",
             MXMOD_VERSION, note);
    if (MessageBoxW(NULL, text, APP_NAME, MB_YESNO | MB_ICONINFORMATION) == IDYES)
        launch(game, dir, NULL);
    return 0;
}

/* ── uninstalling ── */

static void remove_dir_contents(const wchar_t *dir)
{
    wchar_t pattern[P], path[P];
    join(pattern, dir, L"*");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
            continue;
        join(path, dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            RemoveDirectoryW(path); /* a junction: only the link goes, never what it points at */
        else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            remove_dir_contents(path);
            RemoveDirectoryW(path);
        } else {
            SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(path); /* this exe can't go while it runs: the cmd below takes it */
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static int uninstall(const wchar_t *dir)
{
    if (MessageBoxW(NULL,
                    L"Remove the MX Simulator Editor (the editor mod)?\n\nThe game, your tracks and everything you made "
                    L"stay as they are.",
                    APP_NAME, MB_YESNO | MB_ICONQUESTION) != IDYES)
        return 0;
    if (editor_running(dir)) {
        say(MB_ICONWARNING, L"Close the MX Simulator editor first, then remove it again.");
        return 1;
    }
    shortcut(CSIDL_PROGRAMS, NULL, NULL);
    shortcut(CSIDL_DESKTOPDIRECTORY, NULL, NULL);
    RegDeleteKeyW(HKEY_CURRENT_USER, UNINSTALL_KEY);
    remove_dir_contents(dir);
    /* This exe and the folder, once this process has ended. */
    wchar_t cmd[P + 128];
    swprintf(cmd, P + 128, L"cmd.exe /c ping -n 3 127.0.0.1 >nul & rmdir /s /q \"%ls\"", dir);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
        CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    say(MB_ICONINFORMATION, L"The MX Simulator Editor was removed.");
    return 0;
}

/* ── starting the editor ── */

static int start(const wchar_t *dir, const wchar_t *extra)
{
    wchar_t ini[P], game[P] = L"";
    join(ini, dir, INI_NAME);
    GetPrivateProfileStringW(L"game", L"path", L"", game, P, ini);
    if (!game_ok(game)) {
        if (!find_game(game))
            return 1;
        WritePrivateProfileStringW(L"game", L"path", game, ini);
    }
    if (editor_running(dir)) {
        say(MB_ICONINFORMATION, L"The MX Simulator editor is already running.");
        return 0;
    }
    const wchar_t *why = sync(game, dir);
    if (why) {
        say(MB_ICONERROR, L"%ls", why);
        return 1;
    }
    return launch(game, dir, extra) ? 0 : 1;
}

/* Everything on the command line after our own exe's name. */
static const wchar_t *args_after_exe(void)
{
    const wchar_t *s = GetCommandLineW();
    if (*s == L'"') {
        s = wcschr(s + 1, L'"');
        s = s ? s + 1 : L"";
    } else {
        while (*s && *s != L' ' && *s != L'\t')
            s++;
    }
    while (*s == L' ' || *s == L'\t')
        s++;
    return s;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmdline, int show)
{
    (void)inst, (void)prev, (void)cmdline, (void)show;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    wchar_t self[P], self_dir[P], dir[P];
    own_path(self, self_dir);
    if (!editor_dir(dir)) {
        say(MB_ICONERROR, L"Windows didn't say where %%LOCALAPPDATA%% is.");
        return 1;
    }
    const wchar_t *args = args_after_exe();
    int rc;
    if (!_wcsicmp(args, L"--uninstall"))
        rc = uninstall(dir);
    else if (_wcsicmp(self_dir, dir) != 0 || !_wcsicmp(args, L"--install"))
        rc = install(self, dir);
    else
        rc = start(dir, args);
    CoUninitialize();
    return rc;
}

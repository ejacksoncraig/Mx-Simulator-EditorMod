# MX Simulator Tools editor mod (offline only)

An `opengl32.dll` that MX Simulator loads from its own folder. Inside `mx.exe --editor` it adds tools to the game's
track editor: curved gradients, gradient length, profile sections, brush shapes, delete / export / place gradients,
radial sweep. It also lets MX Simulator Tools (Jackson Craig's track-building app, a separate repo) read and write the
editor's terrain live over a local pipe. Its version shows faintly at the top of its panel.

**Offline only.** The mod is a plain
pass-through unless the command line has `--editor` and mx.exe is a build it has an address table for. In every
session it's loaded in, with or without `--editor`, the online tripwire (`src/tripwire.c`) refuses every network call
and offers to close the game. The players' setup below keeps it out of the game's own folder, so online play is never
affected.

## For players: install

Download **`MX Simulator Editor Setup <version>.exe`** from the release and double-click it. That's all: no zip, no
admin prompt, and the game's own folder isn't changed.

- Windows may say "Windows protected your PC", because the setup isn't code-signed. Click **More info**, then
  **Run anyway**. The release lists the file's SHA-256 if you want to check your download.
- It finds MX Simulator by itself (or asks you to pick its folder), then sets up its own folder,
  `%LOCALAPPDATA%\MX Simulator Editor`, with a copy of `mx.exe` and the mod beside it, and adds an
  **MX Simulator Editor** shortcut (the flag with a gold EDITOR banner) to the Start menu and desktop.
- **Edit tracks:** use the MX Simulator Editor shortcut. It opens the track editor with the tools. That copy of the
  game can't go online at all.
- **Play online:** use your normal MX Simulator shortcut, or a join link on the server list. Those open the real game,
  without the mod, exactly as before. Nothing needs uninstalling to switch.
- **Update:** run the newer setup. It replaces the old version and keeps your settings. When MX Simulator itself
  updates, the editor shortcut copies the new `mx.exe` the next time it starts.
- **Uninstall:** Windows Settings, Apps, Installed apps, **MX Simulator Editor (MX Simulator Tools editor mod)**,
  Uninstall. Your tracks and the game stay as they are.
- **Used `install.bat` before?** That put the mod into the game's own folder, which blocks online play there. Run its
  `uninstall.bat` once; the setup reminds you if it finds the old copy.
- Another GL mod in the game folder (MXS Remastered shaders) is copied into the editor folder and chained, so it works
  in the editor too. Its settings in the editor folder are the editor's own.
- The editor tools need a game build the mod knows (`docs/builds.md`); statues and decals need the 2026-05-14
  snapshot (1684).

How it works: Windows loads `opengl32.dll` from the folder the exe runs from, so only the copy in the editor folder
loads the mod. The game looks for its files in `%LOCALAPPDATA%\MX Simulator`, then in the folder named by `MX_HOME`,
then beside `mx.exe` (1684 0x8a1a0); the shortcut starts the copy with `MX_HOME` set to the real game folder, so it
finds the game's `.saf` packs there. Join links use the game's own `mxsimulator:` handler, registered to the real
`mx.exe` by full path, which the setup never touches. The setup and launcher are one exe, `launcher/launcher.c`.

## Working alongside another opengl32.dll (shaders, GL mod loaders)

Both mods want to be `opengl32.dll`, so they chain:

1. `install.ps1` finds a foreign `opengl32.dll` in the game folder (ours is recognised by the `MXMOD_PRETEND_UNARMED` name inside it, which no other DLL has)
   and renames it to `opengl32_mxs.dll`.
2. The game loads ours. `src/proxy.c` loads `opengl32_mxs.dll` if it's beside us, else the system opengl32, and
   forwards every GL export to it. We only hook `wglSwapBuffers` and `glClear` on the way through.
3. `uninstall.ps1` removes ours and renames `opengl32_mxs.dll` back.

Online, the other mod should run on its own: the tripwire blocks the network whenever our DLL is loaded. Keep the two
as separate DLLs rather than merging them. (The players' setup renames nothing in the game folder: it copies the other
DLL into the editor folder as `opengl32_mxs.dll`.)

## Setup (once)

1. Visual Studio Build Tools 2022 with the C++ workload:
   `winget install Microsoft.VisualStudio.2022.BuildTools --override "--passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"`
2. Optional, so builds install without an admin prompt. In an **admin** PowerShell:
   `icacls "C:\Program Files (x86)\MX Simulator" /grant "${env:USERNAME}:(OI)(CI)M"`
3. A scratch track: copy `%LOCALAPPDATA%\MX Simulator\BetterBlank` (or any track) to `ModTest`. Never test the mod on
   a track you care about.

## Build, install, run

```
build.bat
powershell -ExecutionPolicy Bypass -File install.ps1
"C:\Program Files (x86)\MX Simulator\mx.exe" --editor --track ModTest
```

Press TAB until the editor screen shows. The tools are in the panel at the top right. The log
(`%LOCALAPPDATA%\MX Simulator\mxtools\log.txt`) gets its first lines at the game's first frame, which can take a while.
Set `MXMOD_NOHOOKS=1` before starting to leave the game's code untouched, or `MXMOD_READONLY=1` to turn every write
into a log line.

## What it touches

- Never mx.exe's file. Inside `--editor` it patches the editor's draw and key handler in memory (`src/ingame.c`),
  checking the original bytes first and putting them back on unload.
- It reads the editor's heightmap and gradients and writes them the way the game's brush does: heap data only, then
  the game's redraw flag and undo snapshot.
- APP LINK: it listens on `\\.\pipe\mxmod` for local connections only, for MX Simulator Tools (see below).
- Its files: `%LOCALAPPDATA%\MX Simulator\mxtools\` (`log.txt`, `profile-sections.json`, `gradients\`), and
  `mx-tools-curves.json` beside each track.

## Where to read next

- [FEATURES.md](FEATURES.md): everything the mod does, in one short list.
- [DEVELOPERS.md](DEVELOPERS.md): a one-page brief on how it works and how another mod can run alongside it.
- [docs/builds.md](docs/builds.md): the game builds the mod knows and how their addresses were found.
- [.claude/skills/mx-editor-mod/](.claude/skills/mx-editor-mod/SKILL.md): for whoever maintains the mod. A Claude Code
  skill (loaded automatically in this repo) with the game's internals, the in-game tools' findings, and
  `port_build.py` for porting to a new game build. It isn't part of the DLL, so a code review can skip it.

## APP LINK: the code that's only for MX Simulator Tools

MX Simulator Tools is a separate track-building app (its own program and repo, not in here). This mod lets it read
and write the editor's terrain live over a local pipe. That code isn't needed by the in-game tools, and every piece of
it is marked `APP LINK` in the source, so a search finds all of it:

- `src/pipe.c`: the pipe server thread (local connections only).
- `src/protocol.h`: the message format, kept in step with the app's client.
- `src/scene.c`: shapes the app asks the mod to draw over the map.
- `src/game.c`: the request handlers (`handle_*`, `service_request`, `mod_request`) and the `pipe_start()` call.
- `src/ingame.c`: the mouse and key event queue the app reads (`queue`, `ingame_events_json`).

Code comments that name `core/*.py` or `web/*.js` also mean the app's files: the curve tool was ported from the app
line for line, and the two give the same results.

## Files

- `src/proxy.c`: loads the real (or chained) opengl32 and forwards every export; hooks `wglSwapBuffers` and `glClear`.
- `src/tripwire.c`: the online tripwire, armed from DllMain in every session.
- `src/game.c`: the known build, reading the editor state and writing heights on the game thread.
- `src/ingame.c`: the inline hooks (prologue check, trampolines) and what they draw and catch.
- `src/builds.c`: one address table per game build. `src/brush_stub.asm`: the brush-shape patch.
- `src/curvetool.c`, `src/gradtool.c`, `src/pen.c`, `src/curvemath.c`, `src/profile.c`, `src/library.c`,
  `src/stamptool.c` (rut stamps, shelved), `src/decaltool.c` (decal editing in Decals mode), `src/statuetool.c` (the statue group and its Snap to Gradient), `src/bermpreview.c`, `src/sweep.c`, `src/curvefile.c`, `src/json.c`: the in-game tools. `src/log.c`: the log.
- Generated, don't review line by line: `src/exports_gen.h`, `src/opengl32.def`, `src/stubs_masm.asm` are one
  "jump to the real opengl32 function" stub per GL export, written by `tools/gen_exports.py` from `tools/exports.txt`
  (`--from-system` re-reads System32's opengl32.dll).
- `build.bat` (MSVC: the DLL, then the setup with the DLL inside it), `install.ps1`, `uninstall.ps1` (for
  development: they put the DLL in the game folder itself).
- `launcher/launcher.c`: the players' setup and launcher, one exe (`build\MX Simulator Editor Setup.exe`). Installs per
  user into `%LOCALAPPDATA%\MX Simulator Editor`, starts the editor copy with `MX_HOME` set, and uninstalls from
  Windows' installed apps. `launcher/launcher.rc` embeds the DLL and `launcher/editor.ico`, which
  `launcher/make_icon.py` draws from the game's flag icon.
- `package.ps1`: builds, then puts in `dist\` the setup, `MX Simulator Editor Setup <version>.exe`, and the older zip,
  `mxtools-editor-mod-<version>.zip` (the DLL and the two .bat files), printing each one's SHA-256 to publish with the
  release.
- `package/install.bat`, `package/uninstall.bat`: the older install, into the game folder itself (it blocks online play
  there until `uninstall.bat`). They use the DLL beside them, or `..\build\` from a clone. Install only
  copies a DLL that is this mod, keeps another opengl32.dll as `opengl32_mxs.dll` (and puts it back if the copy
  fails); uninstall only deletes the DLL if it is this mod. Both refuse while the game is running.

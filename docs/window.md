# The window

The desktop window on top of the builder: choose the options, folder and name and create the game, or open one made
before; build it, play it, stop it, package it for players. Plan: `FORGE_UI_PLAN.md` in the `Retreat` repository. Not
here: an installer, a bundled toolchain, editing an existing game's modules.

## Start it (PowerShell, from the repository root)

Needs Node and the Retreat-Arena repository cloned next to this repository (or `RETREAT_TEMPLATE`). The first start
builds Forge, which takes a few minutes. `start-forge.bat` (or a double click on it) runs `node scripts/window/start.mjs`.

```powershell
.\start-forge.bat
```

## Parts

| Where | What |
|---|---|
| `forge/retreat_forge_window` | Everything the window does, without a window: command registry, state, what the screen shows, jobs on their own thread, builds and games, output, explaining failures, browser tools needed, command scripts. |
| `forge/retreat_forge_run` | What `build`/`run`/`package` start, and running it in a job object. |
| `forge/retreat_forge_app` | The window: a WebView2 host (`src/web_window.cpp`) and the page in `ui/` (plain TypeScript, compiled by `tools/build_ui.mjs`). It draws the `View` and decides nothing. |
| `forge/retreat_forge_script` | The same session without a window (`--serve`, `--work <folder> <script>...`). |
| `scripts/window/` | Start and the window checks. |
| `scripts/verify/forge_window/` | Command scripts; those in `app/` run on the real window. |

## Commands

One line each, `<id> <arguments>`; the list with its meanings is in `retreat_forge_window` (`command.hpp`). Buttons,
choices and fields carry the line they send (`data-command`, `data-input`); in the page,
`window.__forge.command(line)` does the same. A new thing the window can do is a new command.

## Decisions

- **Options, rules and error texts** come from the builder and the template; the screen is laid out from the lists in
  the `View`.
- **Messages are shared with the command line**, so they name no flag as the only way.
- **While a job runs** the screen asks again every 200 ms. The options, folder and name are locked only while a game is
  created; during a build or game they stay usable, but nothing else starts.
- **A button that cannot be pressed says why** next to it, unless a field already shows the reason.
- **Opening a game** takes its folder from a dialog and shows the name and choices its `retreat-project.json` records.
- **What runs:** `node scripts/cpp/cpp.mjs build native-release` (and `web-release`), `node scripts/game.mjs play`,
  `play-local.bat`, `play-lan.bat`, `node scripts/package.mjs`. Network play is plain HTTP on the local network; Forge
  changes no firewall setting.
- **Cancel, Stop and closing the window end the whole process tree** (a Windows job object); the system also empties
  the job when Forge dies in any other way.
- **One build or game at a time.** The last 400 lines of output are kept and shown.
- **Package for players** (`game.package`, Windows only) runs the game's own `scripts/package.mjs` into its `dist`
  folder and shows that folder and what to do with it, read from the script's `package: folder:` and `package: done:`
  lines. The script lists missing tools first and the window passes the list on.

## Check a change

Scripts use small stand-in games (`scripts/verify/forge_window/fixtures/`, copied into `{work}`), whose processes write
heartbeat files: `assert.still` then proves they ended. Scripts in `windows/` need Windows.

```powershell
node scripts/cpp/cpp.mjs test native-debug
```

```powershell
node scripts/window/check_cpp.mjs
```

Runs every script without a screen and on the real page in a headless browser, with pictures in
`target/snapshots/forge_window/<script>/`: open them.

```powershell
node scripts/window/check_cpp.mjs --app
```

Starts the real window (Windows), drives it through WebView2's debugging port, and closes and kills it during a build to
see that nothing goes on. Not covered by any script: the system's folder dialog behind "Browse" and "Open a game".

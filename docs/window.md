# The window

The desktop window on top of the builder: choose the options, folder and name and create the game,
or open one made before; build it, play it, stop it, package it for players. Plan: `FORGE_UI_PLAN.md` in the `Retreat`
repository. Not here: an installer, a bundled toolchain, editing an existing game's modules.

## Start it (PowerShell, from the repository root)

Needs Rust, Node (with npm) and Retreat-Arena cloned next to this repository. The first start takes
a few minutes and downloads Tauri and TypeScript into the project. `start-forge.bat` (or a double
click on it) checks for Rust and Node and runs `node scripts/window/start.mjs`.

```powershell
.\start-forge.bat
```

## Parts

| Where | What |
|---|---|
| `crates/retreat_forge_window` | Everything the window does, without a window: command registry (`command.rs`), state (`model.rs`), what the screen shows (`view.rs`), jobs on their own thread (`session.rs`), builds and games (`task.rs`), running and ending their processes (`process.rs`), reading their output (`output.rs`), explaining failures (`explain.rs`), browser tools needed (`lan_tools.rs`), command scripts (`script.rs`). |
| `crates/retreat_forge_app` | The Tauri program: one call, `dispatch(line)`, plus the system's folder dialog. |
| `crates/retreat_forge_app/ui` | The screen, plain TypeScript. It draws the `View` and decides nothing. |
| `scripts/window/` | Start, build of the screen files, checks. |
| `scripts/verify/window/` | Command scripts; those in `app/` run on the real window. |

## Commands

One line each, `<id> <arguments>`; the list with its meanings is `COMMANDS` in `command.rs`. Buttons,
choices and fields carry the line they send (`data-command`, `data-input`); in the page,
`window.__forge.command(line)` does the same. A new thing the window can do is a new command.

## Decisions

- **Options, rules and error texts** come from the builder and the template; the screen is laid out
  from the lists in the `View`.
- **Messages are shared with the command line**, so they name no flag as the only way.
- **No web server and no Tauri command line:** `build.rs` builds `ui/dist` and Tauri puts it into
  the program (`custom-protocol`).
- **While a job runs** the screen asks again every 200 ms. The options, folder and name are locked
  only while a game is created; during a build or game they stay usable, but nothing else starts.
- **A button that cannot be pressed says why** next to it, unless a field already shows the reason.
- **Opening a game** takes its folder from a dialog and shows the name and choices its
  `retreat-project.json` records.
- **`default-members`** keeps a plain `cargo run` meaning the command line.
- **What runs** comes from the builder (`build_invocations`, `play_invocation`): `cargo build
  --locked`, `cargo run --locked`, and the game's own `play.bat` and `play-lan.bat` (Windows only).
  "Build" makes the native game; network play builds the browser version itself.
- **Cancel, Stop and closing the window end the whole process tree**: each step runs in a Windows
  job object (elsewhere a process group). The system also empties the job when Forge dies in any
  other way. When a step's own program ends, what it left running is ended too.
- **One build or game at a time.** The last 400 lines of output are kept and shown.
- **Progress** is Cargo's own progress line, asked for with `CARGO_TERM_PROGRESS_WHEN`.
- **Network play** is refused with the commands to run when Node, the browser target or the
  `wasm-bindgen` version of the game's `Cargo.lock` is missing. Forge installs nothing.
- **Package for players** (`game.package`, Windows only) runs the game's own `scripts/package.mjs`
  into its `dist` folder and then shows that folder, what players download and what to do with it,
  read from the script's `package: folder:` and `package: done:` lines. Missing tools are not
  checked by the window: the script lists them first with their commands and the window passes
  that list on (`explain.rs`), so the template is the one place that knows what packaging needs.
  Cancel ends it like a build.

## Check a change

Scripts use small stand-in games (`scripts/verify/window/fixtures/`, copied into `{work}`), whose
processes write heartbeat files: `assert.still` then proves they ended. Scripts in `windows/` need
Windows. A change to how real games build or start also needs a created game built and played in the
window.

```powershell
cargo test --workspace
```

```powershell
node scripts/window/check.mjs
```

Runs every script without a screen and on the real screen in a headless Chrome or Edge, and writes
pictures to `target/snapshots/window/<script>/`: open them.

```powershell
node scripts/window/check.mjs --app
```

Starts the real window (Windows), drives it through WebView2's debugging port and writes pictures.
It also closes the window, and once kills it, during a build, and checks that the build ended. Not
covered by any script: the system's folder dialog behind "Browse" and "Open a game".

CI runs the tests of the builder and the window logic and builds the screen on Linux, and lints the
app on Windows. It runs neither picture check.

## The C++ window (task F2)

Replaces the parts above at cutover. Same page, command ids, screen and messages; what differs:

- **Start it:** `node scripts/cpp/cpp.mjs build native-debug`, then run
  `forge/build/native-debug/retreat_forge_app/retreat_forge_app.exe` (template: `RETREAT_TEMPLATE`).
- **Parts:** `forge/retreat_forge_window`, `forge/retreat_forge_run`, `forge/retreat_forge_app` (WebView2 host and page),
  `forge/retreat_forge_script`. Decisions and what a project must ship: `CLAUDE.md`, "C++ generator".
- **What runs:** `node scripts/cpp/cpp.mjs build native-release` (and `web-release`), `node scripts/game.mjs play`, `play-local.bat`, `play-lan.bat`,
  `node scripts/package.mjs`. Network play is plain HTTP on the local network; Forge changes no firewall setting.
- **Check a change:** `node scripts/cpp/cpp.mjs test native-debug`, `node scripts/window/check_cpp.mjs` and
  `node scripts/window/check_cpp.mjs --app`; pictures in `target/snapshots/forge_window/`.

# The window (Forge window task F1)

The desktop window on top of the builder: choose the options, folder and name, and create the game.
Plan: `FORGE_UI_PLAN.md` in the `Retreat` repository. Not yet here: build, play, stop, opening an
existing project (F2, F3).

## Start it (PowerShell, from the repository root)

Needs Rust, Node (with npm) and Retreat-Arena cloned next to this repository. The first build takes
a few minutes and downloads Tauri and TypeScript into the project.

```powershell
node scripts/window/start.mjs
```

## Parts

| Where | What |
|---|---|
| `crates/retreat_forge_window` | Everything the window does, without a window: command registry (`command.rs`), state (`model.rs`), what the screen shows (`view.rs`), jobs on their own thread (`session.rs`), command scripts (`script.rs`). |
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
- **While a job runs** the screen asks again every 200 ms; fields cannot be changed.
- **`default-members`** keeps a plain `cargo run` meaning the command line.

## Check a change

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

Starts the real window (Windows), drives it through WebView2's debugging port, writes pictures and
closes it. Not covered by any script: the folder dialog behind Browse.

CI runs the tests of the builder and the window logic and builds the screen on Linux, and lints the
app on Windows. It runs neither picture check.

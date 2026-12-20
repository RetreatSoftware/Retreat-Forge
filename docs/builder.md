# The builder (command line)

`forge/retreat_forge_generator` (pure rules), `forge/retreat_forge_disk` (files and git), `forge/retreat_forge_run`
(build and play processes) and `forge/retreat_forge_cli` (the `retreat_forge` program). It turns a game template and a
choice per option into a standalone C++ game project. Not here: a bundled toolchain, installed engine versions,
installers, adding modules to an existing project. The desktop window on top of it: [window.md](window.md).
Decisions and what a project must ship: `CLAUDE.md`, "C++ generator".

## Commands (PowerShell, from this folder)

Build the program once; the commands below then use it as `$forge`:

```powershell
node scripts/cpp/cpp.mjs build native-debug
```

```powershell
$forge = "forge/build/native-debug/retreat_forge_cli/retreat_forge.exe"
& $forge options
& $forge create ..\..\my_game --set rockets=off --set items=inventory
& $forge build ..\..\my_game --web
& $forge run ..\..\my_game
& $forge package ..\..\my_game
```

`run` plays alone (game arguments after `--`); `run <folder> --local [--port n]` starts a server and two windows;
`run <folder> --lan [--port n] [--web-port n] [--lan-address a]` serves browsers on the local network.
`package <folder> [--out <folder>]` makes the game for players: one folder, `dist` in the project unless `--out` says
otherwise, that runs on another Windows PC without Node. It only starts the project's own `scripts/package.mjs`.
`update <folder>` generates again over a project (rewrites Forge's files, never the project's own).

## Decisions

- **Template:** `--template`, else `RETREAT_TEMPLATE`, else the Retreat-Arena folder next to this repository.
  `retreat-project.json` records its commit.
- **A generated game is C++ only:** no Cargo files, no Rust sources (the plan test
  `a_generated_game_has_no_rust_files_and_no_cargo_launchers` proves it).
- **Name:** the folder's name or `--name`; it is the game's package, executable and window title.
- **Checks before writing:** the choices and what they require; then every module of the game with `retreat_manifest`
  and `retreat_resolver`, read from the pinned Retreat-Modules checkout. All files are prepared in memory, written
  beside the folder and renamed into place. A folder with anything in it is never touched.
- **Same selection, same files:** from the same template state.
- **Running:** `--local` and `--lan` only start the project's own `play-local.bat` and `play-lan.bat` (Windows), so a
  project works the same without Forge.

## Verify a change

`node scripts/verify/all.mjs --fast` (the C++ tests the change can reach). A change to what projects contain, or to the
template, is proven by the generator and disk tests (every selection of the fixture template, fake checkouts). The
real thing (a created game built, played and packaged) is a tool to run by hand: create a game from
`forge/templates/arena_modules/`, then `node scripts/game.mjs check --web` and `node scripts/package.mjs` in it.

## Known limits

- Building needs Node (and, for the browser version, the tools the window names).

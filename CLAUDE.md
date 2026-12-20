# Retreat-Forge

The game creation tool of the Retreat ecosystem: a desktop application where developers select modular game features, build a playable game from them, and then customize the generated project with AI assistance.

This file contains project facts and rules only. Personal preferences belong in `CLAUDE.local.md`.

The root `../CLAUDE.md` also applies here. This file may narrow its scope (see "Status") but not relax its rules; its verification and infrastructure rules apply only once this repository has code that needs them.

## Status

Early stage, C++ only since the cutover (2026-12-20; the Rust builder and window were removed, task X1b). The code is the
`forge/` CMake project: the generator, the command-line builder (docs in `docs/builder.md`), the window (select, build,
play, package; `docs/window.md`) and the process control under them. No installer or bundled toolchain yet. Plans live in
the `Retreat` repository: `FORGE_UI_PLAN.md` (window), `PACKAGE_PLAN.md` (packaging). Do not implement anything beyond
what is explicitly requested.

## Ecosystem context

Sibling repositories (cloned next to this one under `Retreat/`): `Retreat-CoreSDK`, `Retreat-Engine-3D`, `Retreat-Modules`, `Retreat-Website`. Vision documents live in the `Retreat` repository: [FRAMEWORK.md](https://github.com/RetreatSoftware/Retreat/blob/main/FRAMEWORK.md) and [PLATFORM.md](https://github.com/RetreatSoftware/Retreat/blob/main/PLATFORM.md). Read `FRAMEWORK.md` (especially "Recorded Technical Decisions") before making architectural decisions.

## Decided direction

- **Desktop application**: a C++ program with a Microsoft Edge WebView2 window and a TypeScript page (decided 2026-12-15, replacing Tauri; "C++ generator" below). Windows only for now. Cloning the repository is for contributors; installers through GitHub Releases are open ("Open decisions").
- **Should bundle the C++ toolchain** (compiler, CMake, vcpkg, Emscripten; pinned by CoreSDK), so developers install nothing else. Not built yet: today the build tools are installed by hand.
- **Installer and launcher role (similar to Unreal's launcher):** Forge installs engine and module versions once into a central location on the developer's machine, with readable source, and updates them independently of Forge itself.
- **Projects are small and reference installed versions.** A project contains the developer's own game code and data, a project file naming the engine version and selected modules, and an AI context file. Developers choose where the project lives. Projects must not contain copies of the engine or modules by default.
- **Module resolution:** Forge reads each module's manifest (capabilities, dependencies, conflicts, configuration), validates the selection, and explains incompatibilities in plain language. CMake only compiles; it is not the plugin system.
- **Build:** selecting features and clicking Build must produce a playable game, not an empty skeleton. Native (server) and WASM (client) targets are both built.
- **AI customization** happens after the first Build, at the lightest level that fits: (1) the game's own code and data; (2) a project-local override of a module, clearly marked in the project file; (3) a named custom engine version. Levels 2 and 3 are exceptions, and the agent explains what the developer now owns.
- **Safeguards for AI changes:** every change is a checkpoint (git commit), is validated by compiling and a smoke run before being accepted, and must not touch currency, balances, or ownership validation.

## Open decisions (do not assume an answer)

- Where the AI agent runs: inside Forge or in the developer's own coding tool pointed at the project.
- Whether the agent may create module overrides without asking (current leaning: ask first).
- Build latency strategy (warm caches, prebuilt artifacts) and signing/notarization of installers.
- Release process and distribution of engine and module versions (today: git checkouts at pins).

## Working rules

- Keep the initial implementation as simple as reasonably possible.
- Do not modify sibling repositories from this one without being asked.
- Write documentation and code comments in English.

## C++ generator (decided 2026-12-15, tasks F1 and F2)

The whole program is the C++ `forge/` folder (CMake project, presets, pins and shim like the other C++ repositories;
`node scripts/cpp/cpp.mjs build|test <preset>`). It replaced the Rust builder and Tauri window at cutover (2026-12-20); the
Rust builder's tests are listed in each C++ test file that replaced them. No lock file.

Libraries (namespace `retreat::forge_<part>`):

- `retreat_forge_generator`: pure rules, also built for the web: name, template spec (`template.json`), option selection,
  module catalog check through `retreat_manifest` and `retreat_resolver` (Retreat-Modules, fetched at `forge/modules.pin`),
  the file plan, and the boilerplate it writes into every project (`boilerplate/`, embedded at build time; a `dot_` file
  prefix becomes `.`, a trailing `.lf` is dropped).
- `retreat_forge_disk` (native only): reads the template folder, fetches the three pinned checkouts with git into the same
  per-PC folders `game/retreat_deps.cmake` uses (`C:/retreat-tools/<name>/<12 hex>`; `RETREAT_CORESDK_DIR`,
  `RETREAT_ENGINE_DIR`, `RETREAT_MODULES_DIR` override a checkout, `RETREAT_*_CACHE` the folder), writes the project through
  `<folder>.forge-partial`, and `update`.
- `retreat_forge_cli`: `retreat_forge options|create|update|build|run|package` (template: `--template`, else `RETREAT_TEMPLATE`,
  else `../Retreat-Arena`). A flag a command does not take is refused (`options` takes only `--template`).
- `retreat_forge_run` (native, Windows): what `build`/`run`/`package` start, and running it in a job object, so that
  everything Forge started ends with it (stop, failure, window closed or process killed). git runs the same way, without a
  console window.
- `retreat_forge_window` (native): the window's state, commands and screen (the command ids and JSON the page reads),
  command scripts.
- `retreat_forge_app`: the window (`retreat_forge_app.exe`; page in `ui/`, compiled by `tools/build_ui.mjs` into `ui/`
  beside it). `retreat_forge_script`: the same session without a window (`--serve`, `--work <folder> <script>...`).

**Webview (decided 2026-12-15).** Microsoft Edge WebView2 (the system's runtime) with our own small Win32 host
(`src/web_window.cpp`). The page sends `{id, line}` and gets `{id, response}`. vcpkg `webview2` 1.0.3800.47 through the overlay
`vcpkg_ports/webview2`: the upstream port's static loader is MSVC-built, which CoreSDK's compiler check refuses, so the
overlay takes the loader DLL from the same package. zserge `webview` was refused (broken for 0.12).

Programs get Forge's own environment unchanged.

**What a project must ship for Play and Package** (the Arena template, task A1): `scripts/game.mjs` (generated; play alone),
`play-local.bat` (`-Port`), `play-lan.bat` (`-Port -WebPort -LanAddress`), `scripts/package.mjs` (`--out`). `play.bat` is the
generated launcher of the alone mode, so the server scripts have their own names. A missing one is refused with its name.

**Checks of the window:** `node scripts/window/check_cpp.mjs` (every script of `scripts/verify/forge_window/`, headless and on
the real page in a browser, with pictures in `target/snapshots/forge_window/`) and `--app` (drives the real window; closes and
kills it during a build and sees that nothing goes on). Run both after a change to the window or to process control.

**Template** = a folder with `template.json` (`modules`, `copy`, `options`, `optional_modules`, `scripts`; per optional module a
project-root `directory`, `requires`, and optional `setup`/`setup_header` called from the generated `optional_glue`) and `game/{coresdk,engine,modules}.pin`. A template is a generated project with every optional
module chosen. The proof template is `forge/templates/arena_modules/`; the Arena template (task A1) follows the same shape.

`scripts.cpp_prefix` (optional; the name is historical, it is not a Rust key) makes the project take only the `.cmds` scripts,
`<prefix><name>` replacing `<name>`: Retreat-Arena uses it for `cpp_walk.cmds` (its own `state.hash`) and `cpp_simulation/`, and
keeps `all.mjs`, `cpp_lists.mjs` and `cpp_net_arena/` out of generated games. An optional module's `directory` is the only
key for its path (`cpp_directory`, the Rust-era override, was removed 2026-12-20, task X2). A template with `leave_out_a_module`
(the Rust format) is refused.

**Project layout** (what A1 and the Dungeon-Crawler tasks follow). The project root holds `retreat-project.json`, `README.md`,
`CLAUDE.md`, `.gitattributes`, `.clang-format`, `.clang-tidy`, `assets/`, `scripts/` and `game/` (the C++ folder: `CMakeLists.txt`,
`CMakePresets.json`, `vcpkg.json`, `retreat_deps.cmake`, the three pins, `app/`, `retreat_game_<part>/` libraries found by glob,
build output in `game/build/`). Every game uses the fixed names `retreat_game_<part>` and namespace `retreat::game_<part>`
(`game` is the `<repo>` token of a generated project); the executable is named after the project (`ProjectName::package`).
`retreat_game_modules` is Forge's (it installs the modules in the resolver's order and registers `game.assert_modules`);
`retreat_game_rules` is the template's (the game's own code): `configure_game(App&)` must insert the game's configuration
resources, call `retreat::game_rules::configure_optional_modules(app)` (which may add module configuration), then
`retreat::game_modules::install_modules(app)`: modules read their configuration while they install.

**Who owns a file.** Forge owns the files listed under `generated` in `retreat-project.json` (build files, scripts, module
installer, tool configs, the engine's `vcpkg.json` renamed to the game); each has a `fnv1a64` fingerprint. Everything else comes
from the template once and is the project's. `create` refuses a non-empty folder. `update` generates
again over a project: it rewrites the generated files, deletes generated files that no longer exist, adds missing template
files, never touches the project's own files, and refuses (naming the files) when a generated file was edited.

**Pins.** `game/coresdk.pin` must equal the engine's `engine/coresdk.pin`, and `game/engine.pin` the engine pinned by
`modules/engine.pin` of the pinned Retreat-Modules (modules are tested with that engine); `create` and `retreat_deps.cmake`
both refuse a mismatch (skipped when a `RETREAT_*_DIR` override is set). Bump order: engine, then CoreSDK pin in the engine,
then Retreat-Modules' `modules/engine.pin`, then the template's pins. The module catalog's engine API version is the engine's
`engine/retreat_engine_api/engine_api_version.txt` (the same value `retreat::engine_api::engine_api_version_text` has).

**Conventions the generator relies on.** The template's `retreat_game_rules/CMakeLists.txt` finds its sources by glob (`src/*.cpp`, `optional/*/*.cpp`), so an optional module's folder that Forge leaves out drops out of the build. Forge's own C++ files start with `// clang-format off` (the project's `format-check` must not ask to change a fingerprinted file). Every verify script ends with `quit` (a headless run without it never exits; `scripts/game.mjs` kills it after 300 s). `update` takes the pins from the project, not the template (a template bump is the project's decision), and refuses a file Forge now generates where the project has its own.
After a module is removed, `update` keeps the game's own code for it and names it (`UpdateReport::left`); the build still compiles that folder, so the user moves or deletes it. A name that gives an invalid vcpkg name (`a__b`, trailing `_`, reserved names) is refused.
Proof (2026-12-15): `retreat_forge create` of `forge/templates/arena_modules/` (arena, health, player_spawn, character_movement, third_person_camera) builds natively and for the web, and `node scripts/game.mjs check --web` passes: `game.assert_modules` in the resolver's order, then a solo player on the graybox arena; pictures `modules_loaded` and `proof_start` natively and in WebGPU and WebGL2.
The check list (`scripts/verify/all.mjs`) holds only the C++ gates. A check runs only the automated tests (the user's rule, 2026-12-17; root `CLAUDE.md`, "When to run which checks").
**A generated game is C++ only** (cutover, task X1b): no Cargo files, no Rust sources, no generated text that mentions Cargo or Rustup; the plan test `a_generated_game_has_no_rust_files_and_no_cargo_launchers` proves it for every selection.

- **Launchers and packaging** (task A1, 2026-12-15): every project gets `play-local.bat` (-Port, -ClientCount, default 2),
  `play-lan.bat` (-Port, -WebPort, -LanAddress) and `scripts/package.mjs` (--out), beside `play.bat`; the logic is
  `scripts/game.mjs local|lan` with `scripts/game_lib.mjs`. The window reads the lines `game: <program>.exe ...` (the game
  is up), `retreat-web: players open ...` and `package: folder:` / `package: done:`. Run on a real Arena project from the
  window on 2026-12-15.
- **Play runs the release builds** (task A2, 2026-12-16): `game.mjs play|local|lan` and the window's build step use
  `native-release` and, for the page, `web-release` (`target/web_play`); `check` stays on the debug builds. A real press
  lasts whole frames, so a debug build's slow frames stretched one click over two or three shots (engine `CLAUDE.md`,
  "C++ input"). The package's web build is compressed by the engine's `build_web.mjs` and served compressed.

## Fast tests (task Q4a, 2026-12-17)

Every C++ test runs in at most 0.1 s (root `CLAUDE.md`, "Working rules"). Before: 11 tests over it, 26 s in all (the window
scripts 21 s); after: none over, about 1.2 s.

- **Process tests** (`retreat_forge_run`): the stand-in game is the native `retreat_forge_run_tree`
  (`tests/fixtures/tree.cpp`, not Node): it starts a child and each holds a named mutex, gone once its process ended.
  `run_tree` ends a job by waiting for each of its processes (the job's active count drops a moment before a process
  has closed its files and mutexes) and looks every 1 ms, not 50.
- **Templates outside git start no git:** `read_template` asks `git rev-parse` only where a `.git` is in the folder or
  above it, or `GIT_DIR` is set (git could find nothing else). `write_project` makes each folder once.
- **Seams for tests (defaults unchanged):** `Session(template, run_step)` takes what runs a build or game step
  (`forge_run::run_tree`); `forge_disk::set_program_stand_in` replaces the programs (git) the disk side starts.
- **Window scripts in the unit test** (`script_test.cpp`): one test per `.forge` script; only the fixture games a script
  names are copied; `{work}/arena_modules` is a small fake template with fake checkouts
  (`retreat_forge_disk/tests/fake_checkouts.hpp`, shared with the disk tests); git is the stand-in, which fails as
  without a network. A script whose `# unit-test-skip: <why>` line says it needs real processes and waits of seconds
  is skipped there; its window part is a `Running.*` test (`running_test.cpp`, a stand-in step that runs until it is
  stopped). Every script still runs unchanged, with real processes and the real template, in
  `scripts/window/check_cpp.mjs` (a tool).

### Rules without a fast test

Run `node scripts/window/check_cpp.mjs` by hand when touching what they cover.

- `cancel.forge`, `play_alone.forge`, `windows/play_local.forge` with real processes: the real build, game and
  `play-local.bat` trees (Node children started with `start /b`) are all ended by Stop. Covered fast: ending a native
  process tree (`RunTree.*`) and the window's states (`Running.*`).
- Creating a game in the window from the real `forge/templates/arena_modules` with the real pinned checkouts
  (`create.forge`, `open.forge`, `problems.forge` used them; now a fake template). Covered fast: `create`/`update`
  against fakes (`CreateTest.*`, `UpdateTest.*`) and the generator's plan tests.
- `create_fails.forge` with a real `git fetch` of a missing repository: the message now comes from the git stand-in's
  failure through the same `cannot fetch` code.

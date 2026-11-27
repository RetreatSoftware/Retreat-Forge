# The builder (build pipeline steps B2 and B3)

`crates/retreat_forge`: a library and the `forge` command line. It turns the arena template and a
choice per option into a standalone game project. Plan: `BUILD_PIPELINE_PLAN.md` in the `Retreat`
repository. Not here: a bundled toolchain, installed engine versions, installers, adding modules to
an existing project. The desktop window on top of it: [window.md](window.md).

## Commands (PowerShell, from this folder)

```powershell
cargo run -- options
```

```powershell
cargo run -- create ..\..\my_game --set rockets=off --set items=inventory
```

```powershell
cargo run -- build ..\..\my_game --web
```

```powershell
cargo run -- run ..\..\my_game
```

`run` plays alone (game arguments after `--`, e.g. `-- --headless --commands <script>`);
`run <folder> --local [--port n]` starts a server and two windows;
`run <folder> --lan [--port n] [--web-port n] [--lan-address a]` serves browsers on the local network.

## Decisions

- **Template:** Retreat-Arena, taken from `--template`, else `RETREAT_TEMPLATE`, else the folder
  next to this repository. Its working files are used; `retreat-project.json` records its commit.
- **What is copied:** `.gitignore`, `Cargo.toml`, `Cargo.lock`, `play*.bat`, `assets/`, `src/`,
  `scripts/` without `scripts/combinations/` (`project.rs`, `COPIED`). Modules are left out exactly as
  `template.json` says; verify scripts the selection cannot run are dropped, and a script folder left
  without scripts goes entirely.
- **Name:** the folder's name or `--name`; it replaces the template's package name and window title in
  every text file.
- **Pins:** the project's `Cargo.lock` is the template's without the left-out packages, so
  `cargo build --locked` uses the template's engine and module commits. `Cargo.toml` has no `rev`:
  pinning there would give the game and the modules two different copies of `retreat_engine_api`.
- **Checks before writing:** the choices and what they require; then every module of the game with
  `retreat_manifest` and `retreat_resolver`, read at the pinned commits through `cargo metadata`.
  All files are prepared in memory, written beside the folder and renamed into place. A folder with
  anything in it is never touched.
- **Same selection, same files:** from the same template state.
- **Running:** `--local` and `--lan` only start the project's own `play.bat` and `play-lan.bat`
  (Windows only), so a project works the same without Forge (`play.rs`).

## Verify a change

`cargo fmt --check`, `cargo clippy --all-targets -- -D warnings`, `cargo test` (needs the template;
CI checks it out and compiles no game.

A change to what projects contain, or to the template, also needs every selection created, built and
played (long; run it in the background, then open the pictures in `target/snapshots/<selection>/`):

```powershell
node scripts/check_selections.mjs
```

All selections share `target/selections/`. Name some to check only those.

## Known limits

- The template's own comments that mention `template.json` stay in a project's sources.
- Building needs Rust (and Node for scripts and the browser version) installed.

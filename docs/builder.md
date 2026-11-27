# The builder (build pipeline step B2)

`crates/retreat_forge`: a library and the `forge` command line. It turns the arena template and a
choice per option into a standalone game project. Plan: `BUILD_PIPELINE_PLAN.md` in the `Retreat`
repository. Not here: a window, a bundled toolchain, installed engine versions, installers, adding
modules to an existing project, and run commands (step B3).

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

## Verify a change

`cargo fmt --check`, `cargo clippy --all-targets -- -D warnings`, `cargo test` (needs the template;
CI checks it out). A change to what projects contain also needs a created project built and played:
create the full and the smallest selection in a folder outside the repositories and run, in each,
the commands under "Verify a change" in its `CLAUDE.md` (and its network check when it has one).

## Known limits

- The template's own comments that mention `template.json` stay in a project's sources.
- Building needs Rust (and Node for scripts and the browser version) installed.

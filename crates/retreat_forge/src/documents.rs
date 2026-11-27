//! The project's own README and AI context file. They say what this project has; numbers and rules
//! stay in the code and the module manifests.

use crate::catalog::Catalog;
use crate::name::ProjectName;
use crate::project::{PROJECT_FILE, ProjectFiles};
use crate::selection::Selection;
use crate::template::Template;

/// Controls an optional module adds to those every arena has.
const MODULE_CONTROLS: &[(&str, &str)] = &[
    ("projectile_launcher", "| Right mouse (hold) | rockets |"),
    ("inventory", "| E | use a health kit |"),
];

/// The verify scripts in the project that run alone, as commands.
fn script_commands(files: &ProjectFiles) -> String {
    files
        .keys()
        // Only verify scripts: others (the package check's player) need a server around them.
        .filter(|path| {
            path.starts_with("scripts/verify/")
                && path.ends_with(".cmds")
                && !path.contains("/network/")
        })
        .map(|path| {
            let mode = if path.contains("/simulation/") {
                " --no-render"
            } else {
                ""
            };
            format!("cargo run -- --headless{mode} --commands {path}\n")
        })
        .collect()
}

fn has_network_check(files: &ProjectFiles) -> bool {
    files.keys().any(|path| path.ends_with("/network/run.mjs"))
}

pub(crate) fn readme(
    name: &ProjectName,
    selection: &Selection,
    modules: &[String],
    catalog: &Catalog,
    files: &ProjectFiles,
) -> String {
    let module_lines: String = modules
        .iter()
        .filter_map(|id| catalog.manifests.iter().find(|found| &found.id == id))
        .map(|manifest| format!("- **{}**: {}\n", manifest.display_name, manifest.summary))
        .collect();
    let controls: String = MODULE_CONTROLS
        .iter()
        .filter(|(module, _)| selection.has(module))
        .map(|(_, row)| format!("{row}\n"))
        .collect();
    let network = if has_network_check(files) {
        "\nThe network check (a server and clients as real processes):\n\n```powershell\ncargo build\n```\n\n```powershell\nnode scripts/verify/network/run.mjs\n```\n"
    } else {
        ""
    };
    format!(
        "# {title}

A third-person arena shooter made with Retreat Forge: two to eight players in timed free-for-all
matches on one computer or over the local network. Asset credits: [assets/CREDITS.md](assets/CREDITS.md).

All commands are PowerShell, run from this folder. The first build takes several minutes.

## Play

Alone (nobody to shoot at):

```powershell
cargo run
```

A server and two windows on this computer:

```powershell
.\\play.bat
```

On the local network, in browsers (needs Node, `rustup target add wasm32-unknown-unknown` and
`wasm-bindgen-cli`; open the address it prints, then Advanced and Proceed at the certificate warning):

```powershell
.\\play-lan.bat
```

## Package for players

One folder, `dist`, to copy to the Windows PC that hosts the game: a smaller browser game and its
server, which need neither Rust nor Node there. Release builds, so the first time takes long; it
also needs `cargo install wasm-opt --locked` and says what else is missing:

```powershell
node scripts/package.mjs
```

There, `start-server.bat` starts it; the folder's README says what players see.

## Controls

| | |
|---|---|
| Mouse | look (the first click takes the mouse, Escape releases it) |
| W A S D | move; Shift sprint, Space jump, Ctrl dash |
| Left mouse (hold) | rifle |
| R | reload |
| Q | swap shoulder |
| Tab (hold) | scoreboard |
{controls}
## What is in this game

{module_lines}
## Check it

```powershell
cargo test
```
{network}",
        title = name.title,
    )
}

pub(crate) fn agent_guide(
    name: &ProjectName,
    template: &Template,
    selection: &Selection,
    files: &ProjectFiles,
) -> String {
    let options: String = selection
        .choices
        .iter()
        .map(|(option, choice)| format!("- `{option}`: `{choice}`\n"))
        .collect();
    let optional = if selection.modules.is_empty() {
        "none".to_string()
    } else {
        selection.modules.join(", ")
    };
    let scripts = script_commands(files);
    format!(
        "# {title}

A Retreat game, created by Retreat Forge from the `{template}` template. It is yours: change it
freely. This file is for AI agents editing it.

Selection (recorded in `{PROJECT_FILE}`):

{options}
Optional modules in this game: {optional}.

## Rules

- This project holds the game's own code, data and settings. The engine and the modules are git
  dependencies pinned by `Cargo.lock`; build with `--locked` and change the pins only on purpose.
  Do not copy engine or module code into the project.
- All code is written for agents to read and change: explicit, small units, documented why.
- Every change is verified (below) and committed before the next one.
- Never add a platform check (`cfg(target_arch = \"wasm32\")`); the game builds natively and for the
  browser from the same code.

## Layout

- `src/arena_game.rs`: the modules every arena has, the map, the players, the numbers of rifle,
  health, match and HUD, camera and lights.
- `src/modules/<id>/`: one folder per optional module (wiring, numbers, tests), listed in
  `src/modules/mod.rs`; `src/optional_module.rs` says how they fit in. (Comments mentioning
  `template.json` refer to the template this project came from.)
- `src/net_play_tests.rs`: server and clients in one process; `arena_preset_full_match` plays a
  whole match.
- `assets/`: models and sounds (`scripts/sounds/generate.mjs` makes the sounds).
- `scripts/verify/`: command scripts that play the game and assert what happens; those with
  pictures write PNGs to `target/snapshots/`: open them.
- `scripts/package.mjs`: the game for players in `dist/` (release builds of the browser game and
  the server; `dist/` is not committed).

## Verify a change

```powershell
cargo fmt --check
cargo clippy --all-targets -- -D warnings
cargo test
cargo check --target wasm32-unknown-unknown
{scripts}```

A changed rule or number may need its script updated: scripts are the specification. If
`walk.cmds` exists, its `state.hash` changes whenever the simulation does; record the new value only
after the other checks pass.
",
        title = name.title,
        template = template.spec.template,
    )
}

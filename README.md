# Retreat-Forge

A game creation tool for developers.

1. **Select** modular game features through an interface (checkboxes).
2. **Build** — the selected features are resolved and automatically assembled into a playable game template (not an empty skeleton).
3. **Customize** the generated project with AI assistance, adapting mechanics, rules, and content. The code stays fully accessible and editable.

If a combination of features is incompatible, Forge explains why instead of producing a broken project.

## Part of the Retreat ecosystem

- [Retreat-CoreSDK](https://github.com/RetreatSoftware/Retreat-CoreSDK) — shared SDK
- [Retreat-Website](https://github.com/RetreatSoftware/Retreat-Website) — web platform
- [Retreat-Modules](https://github.com/RetreatSoftware/Retreat-Modules) — pluggable gameplay systems
- [Retreat-Engine-3D](https://github.com/RetreatSoftware/Retreat-Engine-3D) — 3D game engine

## What works today

Retreat Forge makes the arena shooter with the modules you choose, as a project of its own, and
builds and plays it: in a desktop window ([docs/window.md](docs/window.md)) or on the command line
([docs/builder.md](docs/builder.md)). It runs from this source folder.

## The window (Windows)

Needed: [Rust](https://rustup.rs), [Node](https://nodejs.org), and Retreat-Arena cloned next to
this repository.

Double-click `start-forge.bat` in this folder, or run it from PowerShell here:

```powershell
.\start-forge.bat
```

The first start takes a few minutes. Then:

1. Choose what is in the game.
2. Choose an empty or new folder for it, outside the repositories.
3. Press **Create game**.
4. Press **Play alone**, **Two players on this computer** or **Network play in browsers**. A game's
   first build takes about 10 minutes (6-core PC); **Cancel** and **Stop** end it.

**Open a game…** brings back a game made earlier. Network play needs two more tools, once per
computer; the window names them when they are missing:

```powershell
rustup target add wasm32-unknown-unknown
```

```powershell
cargo install wasm-bindgen-cli --version 0.2.130 --locked
```

## The command line (Windows, PowerShell)

Needed: [Rust](https://rustup.rs), [Node](https://nodejs.org) for the browser version, and
Retreat-Arena cloned next to this repository. Run the commands from this repository's folder.

The choices (`rockets`: `on` or `off`; `items`: `none`, `inventory` or `loot`; an option left out
takes its default):

```powershell
cargo run -- options
```

Make a game in a new folder outside the repositories:

```powershell
cargo run -- create ..\..\my_game --set rockets=on --set items=loot
```

Play alone (nobody to shoot at). A new project's first build takes about 8 minutes (6-core PC); with
the browser version its `target/` reaches about 6 GB:

```powershell
cargo run -- run ..\..\my_game
```

A server and two windows on this computer:

```powershell
cargo run -- run ..\..\my_game --local
```

For browsers on the local network (its first build takes about 7 minutes more), once per computer:

```powershell
rustup target add wasm32-unknown-unknown
```

```powershell
cargo install wasm-bindgen-cli --version 0.2.130 --locked
```

```powershell
cargo run -- run ..\..\my_game --lan
```

Open the address it prints in Chrome or Edge on each device, then choose Advanced and Proceed at the
certificate warning. Allow the app on private networks if Windows asks (TCP 8443, UDP 5000).
Ctrl+C stops the server. The project's own `README.md` has the controls.

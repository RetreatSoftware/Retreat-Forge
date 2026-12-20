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

Retreat Forge makes the arena shooter with the modules you choose, as a C++ project of its own, and builds and plays
it: in a desktop window ([docs/window.md](docs/window.md)) or on the command line ([docs/builder.md](docs/builder.md)).
It runs from this source folder.

## The window (Windows)

Needed: [Node](https://nodejs.org), the Visual Studio C++ tools the Retreat build uses (the first build says what is
missing), and Retreat-Arena cloned next to this repository.

Double-click `start-forge.bat` in this folder, or run it from PowerShell here:

```powershell
.\start-forge.bat
```

The first start takes a few minutes. Then:

1. Choose what is in the game.
2. Choose an empty or new folder for it, outside the repositories.
3. Press **Create game**.
4. Press **Play alone**, **Two players on this computer** or **Network play in browsers**. A game's first build takes
   several minutes; **Cancel** and **Stop** end it.

**Open a game…** brings back a game made earlier. Network play needs Node and Emscripten for the browser build; the
window names what is missing. Forge installs nothing.

## The command line (Windows, PowerShell)

Build it once, from this folder, then see [docs/builder.md](docs/builder.md) for `options`, `create`, `update`, `build`,
`run` and `package`:

```powershell
node scripts/cpp/cpp.mjs build native-debug
```

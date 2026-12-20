#!/usr/bin/env node
// Starts the Forge window from this source folder: builds `retreat_forge_app` (the first time this takes a while:
// the dependencies compile) and runs it. Run by `start-forge.bat`; also on its own, from the repository root:
//
//   node scripts/window/start.mjs
//
// The template Forge makes games from is `RETREAT_TEMPLATE`, else the Retreat-Arena folder next to this repository.
import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..", "..");
const preset = "native-release";

function fail(message) {
  console.error(message);
  process.exit(1);
}

const build = spawnSync("node", [join(root, "scripts", "cpp", "cpp.mjs"), "build", preset], { cwd: root, stdio: "inherit" });
if (build.status !== 0) fail(`The build of Forge failed (node scripts/cpp/cpp.mjs build ${preset}); the lines above say why.`);

const app = join(root, "forge", "build", preset, "retreat_forge_app", "retreat_forge_app.exe");
if (!existsSync(app)) fail(`The build finished but ${app} is missing: run node scripts/cpp/cpp.mjs build ${preset} and read its output.`);

const run = spawnSync(app, [], { cwd: root, stdio: "inherit" });
process.exit(run.status ?? 1);

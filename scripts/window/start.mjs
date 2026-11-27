#!/usr/bin/env node
// Starts the Forge window from the source folder (needs Rust and Node):
//
//   node scripts/window/start.mjs
import { spawnSync } from "node:child_process";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..", "..");
const result = spawnSync("cargo", ["run", "--locked", "-p", "retreat_forge_app"], { cwd: root, stdio: "inherit" });
process.exit(result.status ?? 1);

#!/usr/bin/env node
// Every check of Retreat-Forge: THE gate list of this repository (the check queue runs exactly
// `node scripts/verify/all.mjs` on a plain clone). Runner, options and lanes: the engine's
// `scripts/checks/run_checks.mjs`; gate fields: `scripts/checks/gate_list.mjs`.
//
//   node scripts/verify/all.mjs                           finished-task check
//   node scripts/verify/all.mjs --fast                     formats and the tests of what changed
//   node scripts/verify/all.mjs --list                     the plan
//
// The C++ gates use `scripts/cpp/cpp.mjs` (the shim of CoreSDK's tool) building in `forge/build/`. Check logs land in
// `target/checks/`.

import { existsSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

import { CPP_SIMULATION_FOLDERS } from "./cpp_lists.mjs";

const SELF = fileURLToPath(import.meta.url);
const ROOT = resolve(SELF, "..", "..", "..");

/** The shared runner's folder: `RETREAT_CHECKS_DIR` (the check queue sets it), else the engine checkout beside this repository. */
function checksFolder() {
  const set = process.env.RETREAT_CHECKS_DIR;
  if (set && existsSync(join(set, "run_checks.mjs"))) return set;
  for (let folder = ROOT; folder !== dirname(folder); folder = dirname(folder)) {
    const found = join(folder, "Retreat-Engine-3D", "scripts", "checks");
    if (existsSync(join(found, "run_checks.mjs"))) return found;
  }
  throw new Error(`no check runner: clone Retreat-Engine-3D beside ${ROOT} or set RETREAT_CHECKS_DIR to its scripts/checks`);
}

const load = (file) => import(pathToFileURL(join(checksFolder(), file)).href);
const { cppGates } = await load("cpp_gates.mjs");

export const GATES = [...cppGates({ simulationFolders: CPP_SIMULATION_FOLDERS })];

if (process.argv[1] && resolve(process.argv[1]) === SELF) {
  const { runChecks } = await load("run_checks.mjs");
  process.exit(await runChecks({ root: ROOT, entries: GATES, argv: process.argv.slice(2), title: "forge checks" }));
}

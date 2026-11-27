#!/usr/bin/env node
// Proves that every selection of the template makes a game that builds and plays: creates each with
// `forge create`, then checks it (format, lint, tests with a full match, WebAssembly check, build),
// plays every verify script it was given through `forge run`, and runs its network check if it has
// one. Run from the repository root:
//
//   node scripts/check_selections.mjs                          all selections
//   node scripts/check_selections.mjs rockets_off_items_none   only those named
//   node scripts/check_selections.mjs --list                   their names, nothing built
//
// Projects are made in the system's temporary directory (or --work <folder>) and deleted when they
// pass; all share the build folder target/selections/. Their snapshots: target/snapshots/<name>/.
// The template is found as `forge` finds it (RETREAT_TEMPLATE, else ../Retreat-Arena).
import { spawnSync } from "node:child_process";
import { cpSync, existsSync, readdirSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const template = process.env.RETREAT_TEMPLATE ?? resolve(root, "..", "Retreat-Arena");
const spec = JSON.parse(readFileSync(join(template, "template.json"), "utf8"));
const buildFolder = join(root, "target", "selections");
const forge = join(root, "target", "debug", process.platform === "win32" ? "forge.exe" : "forge");

const args = process.argv.slice(2);
const listOnly = args.includes("--list");
const workIndex = args.indexOf("--work");
const work = workIndex >= 0 ? resolve(args[workIndex + 1]) : join(tmpdir(), "retreat-forge-selections");
// Everything else is a selection's name.
const wanted = args.filter((arg, index) => !arg.startsWith("--") && (workIndex < 0 || index !== workIndex + 1));

function fail(message) {
  console.error(`selections: FAIL: ${message}`);
  process.exit(1);
}

/** Every choice of every option: `{ name, sets }`. */
function selections() {
  let all = [[]];
  for (const option of spec.options) {
    all = all.flatMap((before) => option.choices.map((choice) => [...before, [option.id, choice.id]]));
  }
  return all.map((sets) => ({ name: sets.map((pair) => pair.join("_")).join("_"), sets }));
}

function run(folder, what, command, commandArgs) {
  const result = spawnSync(command, commandArgs, {
    cwd: folder,
    env: { ...process.env, CARGO_TARGET_DIR: folder === root ? join(root, "target") : buildFolder },
    encoding: "utf8",
    maxBuffer: 1 << 28,
  });
  if (result.status !== 0) {
    const output = `${result.stdout ?? ""}${result.stderr ?? ""}${result.error ?? ""}`;
    fail(`${what} failed in ${folder}\n${output.split("\n").slice(-60).join("\n")}`);
  }
  console.log(`selections:   ok  ${what}`);
}

/** The project's verify scripts that run in one process. */
function scripts(folder) {
  return readdirSync(join(folder, spec.scripts.directory), { recursive: true })
    .map((path) => path.replaceAll("\\", "/"))
    .filter((path) => path.endsWith(".cmds") && !path.startsWith("network/"))
    .sort();
}

const known = selections();
const unknown = wanted.filter((name) => !known.some((selection) => selection.name === name));
if (unknown.length) fail(`unknown selection(s) ${unknown.join(", ")}; known: ${known.map((s) => s.name).join(", ")}`);
const chosen = known.filter((selection) => !wanted.length || wanted.includes(selection.name));
if (listOnly) {
  for (const { name } of chosen) console.log(`selections: ${name}`);
  process.exit(0);
}

run(root, "build forge", "cargo", ["build", "--locked"]);
for (const { name, sets } of chosen) {
  console.log(`selections: ${name}`);
  const folder = join(work, name);
  rmSync(folder, { recursive: true, force: true });
  run(root, "forge create", forge, ["create", folder, "--template", template, ...sets.flatMap((pair) => ["--set", pair.join("=")])]);
  run(folder, "cargo fmt --check", "cargo", ["fmt", "--check"]);
  run(folder, "cargo clippy", "cargo", ["clippy", "--locked", "--all-targets", "--", "-D", "warnings"]);
  run(folder, "cargo test", "cargo", ["test", "--locked"]);
  run(folder, "cargo check for WebAssembly", "cargo", ["check", "--locked", "--target", "wasm32-unknown-unknown"]);
  run(folder, "forge build", forge, ["build", folder]);
  for (const script of scripts(folder)) {
    const mode = script.startsWith("simulation/") ? ["--no-render"] : [];
    const path = `${spec.scripts.directory}/${script}`;
    run(folder, path, forge, ["run", folder, "--", "--headless", ...mode, "--commands", path]);
  }
  if (existsSync(join(folder, spec.scripts.directory, "network", "run.mjs"))) {
    run(folder, "network check", process.execPath, [`${spec.scripts.directory}/network/run.mjs`, "--software-renderer"]);
  }
  const pictures = join(root, "target", "snapshots", name);
  rmSync(pictures, { recursive: true, force: true });
  cpSync(join(folder, "target", "snapshots"), pictures, { recursive: true });
  // The game's own build output (several hundred MB a project); dependencies stay shared.
  run(folder, "cargo clean of the project", "cargo", ["clean", "-p", name]);
  rmSync(folder, { recursive: true });
}
console.log("selections: PASS");

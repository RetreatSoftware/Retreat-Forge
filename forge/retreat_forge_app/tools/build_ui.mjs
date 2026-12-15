#!/usr/bin/env node
// Builds the screen of the Forge window: ../ui -> <out folder>. Installs the pinned TypeScript inside ui/ the first time.
// Run by retreat_forge_app/CMakeLists.txt; also on its own: node build_ui.mjs <out folder>
import { spawnSync } from "node:child_process";
import { copyFileSync, existsSync, mkdirSync, readFileSync, rmSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ui = resolve(dirname(fileURLToPath(import.meta.url)), "..", "ui");
const out = process.argv[2];

function fail(message) {
  console.error(`build_ui: ${message}`);
  process.exit(1);
}

function version(path, pick) {
  return existsSync(path) ? pick(JSON.parse(readFileSync(path, "utf8"))) : undefined;
}

const wanted = version(join(ui, "package-lock.json"), (lock) => lock.packages["node_modules/typescript"].version);
const installed = version(join(ui, "node_modules", "typescript", "package.json"), (found) => found.version);
if (!installed || installed !== wanted) {
  // npm is a .cmd file on Windows, which only a shell starts.
  const result = spawnSync("npm ci --no-audit --no-fund", { cwd: ui, shell: true, stdio: ["ignore", "inherit", "inherit"] });
  if (result.status !== 0) fail("`npm ci` failed in forge/retreat_forge_app/ui; it needs npm and, the first time, a network connection");
}

if (!out) fail("usage: node build_ui.mjs <out folder>");
const dist = resolve(out);
rmSync(dist, { recursive: true, force: true });
mkdirSync(dist, { recursive: true });
const compiled = spawnSync(process.execPath, [join(ui, "node_modules", "typescript", "bin", "tsc"), "-p", ui, "--outDir", dist], { stdio: ["ignore", "inherit", "inherit"] });
if (compiled.status !== 0) fail("TypeScript found errors (above)");
for (const file of ["index.html", "style.css"]) copyFileSync(join(ui, file), join(dist, file));

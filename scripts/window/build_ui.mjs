#!/usr/bin/env node
// Builds the screen of the Forge window: crates/retreat_forge_app/ui -> ui/dist. Installs the
// pinned TypeScript inside ui/ the first time. Run by the app's build.rs; also on its own:
//
//   node scripts/window/build_ui.mjs
import { spawnSync } from "node:child_process";
import { copyFileSync, existsSync, mkdirSync, readFileSync, rmSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ui = resolve(dirname(fileURLToPath(import.meta.url)), "..", "..", "crates", "retreat_forge_app", "ui");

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
  if (result.status !== 0) fail("`npm ci` failed in crates/retreat_forge_app/ui; it needs npm and, the first time, a network connection");
}

const dist = join(ui, "dist");
rmSync(dist, { recursive: true, force: true });
mkdirSync(dist, { recursive: true });
const compiled = spawnSync(process.execPath, [join(ui, "node_modules", "typescript", "bin", "tsc"), "-p", ui], { stdio: ["ignore", "inherit", "inherit"] });
if (compiled.status !== 0) fail("TypeScript found errors (above)");
for (const file of ["index.html", "style.css"]) copyFileSync(join(ui, file), join(dist, file));

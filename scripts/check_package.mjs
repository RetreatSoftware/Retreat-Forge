#!/usr/bin/env node
// Proves that a packaged game works away from its project (package plan P3): creates a game with
// `forge create` (every option at its default), packages it with `forge package`, copies the package
// to another folder (with a space in its path) and deletes the project, then starts the server with
// the copy's own start-server.bat, with Rust, Cargo and Node taken off its PATH, and has a headless
// browser open the served page, pass the certificate warning, join and walk by script. Windows only.
// Run from the repository root (long: two release builds the first time):
//
//   node scripts/check_package.mjs [--work <folder>]
//
// Asserts: the package holds what its README promises and no verify scripts; the server program needs
// no Visual C++ runtime; its record's sizes are what the engine measures; the sizes stay within the
// budgets below; the server sends the Brotli copy to a browser that takes it and the plain file to
// one that does not; the browser script passes. Pictures: target/snapshots/web/package_*.png (open
// them). Builds go to target/package-check/, kept between runs.
import { spawn, spawnSync } from "node:child_process";
import { cpSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync } from "node:fs";
import { request } from "node:https";
import { tmpdir } from "node:os";
import { delimiter, dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const forge = join(root, "target", "debug", "forge.exe");
const buildFolder = join(root, "target", "package-check");
/** The browser script, from the template; the check adds it to its copy of the page. */
const PLAYER_SCRIPT = "scripts/package_check/player.cmds";
/**
 * Budgets (bytes), a guard against growth: the plan's aims are a download of at most 15 MB and
 * 35 MB unpacked (PACKAGE_PLAN.md in the Retreat repository); measured values are in its P1 row.
 */
const DOWNLOAD_BUDGET = 15_000_000;
const UNPACKED_BUDGET = 40_000_000;
const TIMEOUT_MS = 900_000;

const args = process.argv.slice(2);
const workIndex = args.indexOf("--work");
const work = workIndex >= 0 ? resolve(args[workIndex + 1]) : join(tmpdir(), "retreat-forge-package");
if (args.length !== (workIndex >= 0 ? 2 : 0)) fail("usage: node scripts/check_package.mjs [--work <folder>]");
const project = join(work, "packaged_game");
const copy = join(work, "another computer", "Packaged Game");
let server = null;

function fail(message) {
  console.error(`package check: FAIL: ${message}`);
  if (server) stopServer();
  process.exit(1);
}

function run(what, command, commandArgs, cwd = root) {
  console.log(`package check: ${what}`);
  const result = spawnSync(command, commandArgs, {
    cwd,
    env: { ...process.env, CARGO_TARGET_DIR: cwd === root ? join(root, "target") : buildFolder },
    stdio: "inherit",
  });
  if (result.status !== 0) fail(`${what} failed (${result.error ?? `exit ${result.status}`}); its messages are above`);
}

function listFiles(folder) {
  return readdirSync(folder, { recursive: true })
    .map((path) => path.replaceAll("\\", "/"))
    .filter((path) => statSync(join(folder, path)).isFile());
}

/** A server program built with the C runtime linked in names none of its DLLs. */
function checkNoRuntimeDlls(exe) {
  const text = readFileSync(exe).toString("latin1").toLowerCase();
  for (const dll of ["vcruntime140", "msvcp140", "ucrtbase.dll", "api-ms-win-crt-"]) {
    if (text.includes(dll)) fail(`${exe} needs ${dll}, which another PC may lack; the C runtime must be linked in`);
  }
}

/** The environment of a PC without Rust or Node: nothing of theirs on PATH, no build variables. */
function bareEnvironment() {
  const env = {};
  for (const [name, value] of Object.entries(process.env)) {
    if (/^(CARGO|RUST|BEVY_)/i.test(name)) continue;
    env[name] = value;
  }
  const pathName = Object.keys(env).find((name) => name.toUpperCase() === "PATH") ?? "PATH";
  env[pathName] = (env[pathName] ?? "")
    .split(delimiter)
    .filter((entry) => !/\.cargo|\.rustup|nodejs|npm/i.test(entry))
    .join(delimiter);
  return { ...env, RETREAT_PORT: "0", RETREAT_WEB_PORT: "0" };
}

function stopServer() {
  spawnSync("taskkill", ["/pid", String(server.child.pid), "/t", "/f"], { stdio: "ignore" });
}

/** `{ encoding, length }` of a file the server sends. */
function fetchFrom(url, acceptEncoding) {
  return new Promise((done, failed) => {
    // The server's own certificate, as a player accepts it at the warning.
    const asked = request(url, { rejectUnauthorized: false, headers: { "Accept-Encoding": acceptEncoding } }, (answer) => {
      let length = 0;
      answer.on("data", (chunk) => (length += chunk.length));
      answer.on("end", () => done({ status: answer.statusCode, encoding: answer.headers["content-encoding"] ?? null, length }));
    });
    asked.on("error", failed);
    asked.end();
  });
}

async function waitFor(what, check) {
  const deadline = Date.now() + TIMEOUT_MS;
  for (;;) {
    const found = check();
    if (found) return found;
    if (server.exited !== null) fail(`the server ended (code ${server.exited}) while waiting for ${what}:\n${server.output}`);
    if (Date.now() > deadline) fail(`timed out waiting for ${what}`);
    await new Promise((done) => setTimeout(done, 200));
  }
}

if (process.platform !== "win32") fail("packages are for Windows; run this on Windows");
run("build forge", "cargo", ["build", "--locked", "-p", "retreat_forge"]);
rmSync(work, { recursive: true, force: true, maxRetries: 60, retryDelay: 500 });
mkdirSync(work, { recursive: true });
run("create a game", forge, ["create", project]);
run("package it (two release builds; the first time takes long)", forge, ["package", project], project);

const dist = join(project, "dist");
const files = listFiles(dist);
for (const needed of ["start-server.bat", "README.md", "retreat-package.json", "packaged_game.exe", "web/index.html", "web/packaged_game_bg.wasm", "web/packaged_game_bg.wasm.br"]) {
  if (!files.includes(needed)) fail(`the package lacks ${needed}; it has ${files.join(", ")}`);
}
if (files.some((file) => file.startsWith("web/scripts/"))) fail("the package holds verify scripts; it should hold only what players need");
checkNoRuntimeDlls(join(dist, "packaged_game.exe"));

// The engine's own rule of what counts, from the engine version the game is built with.
const { engineCheckout } = await import(pathToFileURL(join(project, "scripts", "web", "engine_checkout.mjs")).href);
const engine = engineCheckout();
const { measureWebFolder, megabytes } = await import(pathToFileURL(join(engine, "scripts", "web", "web_sizes.mjs")).href);
const record = JSON.parse(readFileSync(join(dist, "retreat-package.json"), "utf8"));
const sizes = measureWebFolder(join(dist, "web"));
if (JSON.stringify(record.sizes) !== JSON.stringify(sizes)) fail(`the record says ${JSON.stringify(record.sizes)}, the folder measures ${JSON.stringify(sizes)}`);
if (sizes.downloadBytes > DOWNLOAD_BUDGET) fail(`players download ${megabytes(sizes.downloadBytes)}, over the budget of ${megabytes(DOWNLOAD_BUDGET)}`);
if (sizes.uncompressedBytes > UNPACKED_BUDGET) fail(`unpacked it is ${megabytes(sizes.uncompressedBytes)}, over the budget of ${megabytes(UNPACKED_BUDGET)}`);

// Another computer: only the package, at a path with a space, and no project left behind.
cpSync(dist, copy, { recursive: true });
const runner = join(engine, "scripts", "web", "run_in_browser.mjs");
mkdirSync(dirname(join(copy, "web", PLAYER_SCRIPT)), { recursive: true });
cpSync(join(project, PLAYER_SCRIPT), join(copy, "web", PLAYER_SCRIPT));
rmSync(project, { recursive: true, force: true });

console.log(`package check: start ${join(copy, "start-server.bat")} without Rust or Node on its PATH`);
// `.\`: Windows may be set not to run programs from the current folder by bare name.
const child = spawn("cmd.exe", ["/d", "/c", ".\\start-server.bat"], { cwd: copy, env: bareEnvironment(), stdio: ["ignore", "pipe", "pipe"] });
server = { child, output: "", exited: null };
const collect = (chunk) => (server.output += chunk.toString().replace(/\u001b\[[0-9;]*m/g, ""));
child.stdout.on("data", collect);
child.stderr.on("data", collect);
child.on("exit", (code) => (server.exited = code));
const page = (await waitFor("the server to serve the page", () => server.output.match(/retreat-web: on this computer: (https:\/\/\S+)/)))[1];
console.log(`package check: the server serves ${page}`);

const wasm = `${page}packaged_game_bg.wasm`;
const compressed = await fetchFrom(wasm, "gzip, deflate, br, zstd");
const brBytes = statSync(join(copy, "web", "packaged_game_bg.wasm.br")).size;
if (compressed.status !== 200 || compressed.encoding !== "br" || compressed.length !== brBytes) {
  fail(`a browser that takes Brotli got ${JSON.stringify(compressed)}, not the ${brBytes}-byte .br copy`);
}
const plain = await fetchFrom(wasm, "gzip");
if (plain.encoding !== null || plain.length !== sizes.wasmBytes) fail(`a browser without Brotli got ${JSON.stringify(plain)}, not the ${sizes.wasmBytes}-byte file`);

console.log(`package check: a browser joins ${page} and walks (${PLAYER_SCRIPT})`);
const browser = spawnSync(process.execPath, [runner, PLAYER_SCRIPT, "--url", page, "--query", "real_time=1", "--timeout", String(TIMEOUT_MS / 1000)], {
  cwd: root,
  stdio: "inherit",
});
stopServer();
if (browser.status !== 0) fail(`the browser script failed (exit ${browser.status}); server output:\n${server.output}`);
// Windows lets go of the ended server's files a moment later.
if (server.exited === null) await new Promise((done) => child.on("exit", done));
try {
  rmSync(work, { recursive: true, force: true, maxRetries: 60, retryDelay: 500 });
} catch (error) {
  console.log(`package check: could not delete ${work} (${error.code}); delete it by hand`);
}
console.log(
  `package check: sizes: wasm ${megabytes(sizes.wasmBytes)}, ${sizes.files} files ${megabytes(sizes.uncompressedBytes)} unpacked (aim 35 MB), download ${megabytes(sizes.downloadBytes)} (aim 15 MB)`,
);
console.log("package check: pictures: target/snapshots/web/package_joined.png, target/snapshots/web/package_walked.png");
console.log("package check: PASS");

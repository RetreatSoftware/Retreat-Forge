#!/usr/bin/env node
// Checks the Forge window. Run from the repository root:
//
//   node scripts/window/check.mjs          every script of scripts/verify/window/: without a screen
//                                          (as `cargo test` does), then on the real screen files in
//                                          a headless browser, with pictures
//   node scripts/window/check.mjs --app    starts the real desktop window and drives it with
//                                          scripts/verify/window/app/ (Windows; a window shows up).
//                                          A script named close_* leaves a job running: the window
//                                          is then closed, and once killed, and nothing the job
//                                          started may go on.
//
// Scripts in windows/ run on Windows only. Each script finds the fixture games (fixtures/) in
// {work}.
//
// Pictures: target/snapshots/window/<script>/<snapshot name>.png - open them. In the browser the
// screen talks to the same backend as in the app (forge-window-script --serve). The app is driven
// through WebView2's debugging port. Every script line goes through `window.__forge.command`.
import { spawn, spawnSync } from "node:child_process";
import { cpSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, statSync } from "node:fs";
import { createServer } from "node:http";
import { createServer as createNetServer } from "node:net";
import { tmpdir } from "node:os";
import { basename, dirname, extname, join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";
import { headlessPage, Page, pageOnPort, sleep } from "./browser.mjs";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..", "..");
const scripts = join(root, "scripts", "verify", "window");
const dist = join(root, "crates", "retreat_forge_app", "ui", "dist");
const pictures = join(root, "target", "snapshots", "window");
const program = (name) => join(root, "target", "debug", process.platform === "win32" ? `${name}.exe` : name);
const types = { ".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".css": "text/css; charset=utf-8" };
// The app's own window size (tauri.conf.json).
const [windowSettings] = JSON.parse(readFileSync(join(root, "crates", "retreat_forge_app", "tauri.conf.json"), "utf8")).app.windows;

function run(command, args) {
  const result = spawnSync(command, args, { cwd: root, stdio: "inherit" });
  if (result.status !== 0) throw new Error(`\`${basename(command)} ${args.join(" ")}\` failed (messages above)`);
}

const scriptsIn = (folder) => readdirSync(folder).filter((name) => name.endsWith(".forge")).sort().map((name) => join(folder, name));
/** The scripts that run without the real window on this system. */
const ownScripts = () => [...scriptsIn(scripts), ...(process.platform === "win32" ? scriptsIn(join(scripts, "windows")) : [])];

/** Removes a folder whose programs may still be letting go of it. */
function remove(folder) {
  try {
    rmSync(folder, { recursive: true, force: true, maxRetries: 40, retryDelay: 250 });
  } catch (error) {
    console.warn(`window: left the temporary folder ${folder} behind (${error.code})`);
  }
}

/** A work folder holding the fixture games. */
function makeWork() {
  const work = mkdtempSync(join(tmpdir(), "retreat-forge-window-"));
  cpSync(join(scripts, "fixtures"), work, { recursive: true });
  return work;
}

/** Runs one script on a page that shows the window's screen, with its files in `work`. */
async function play(page, script, work) {
  const name = basename(script, ".forge");
  const into = join(pictures, name);
  rmSync(into, { recursive: true, force: true });
  mkdirSync(into, { recursive: true });
  await page.until("Boolean(window.__forge) && document.querySelector('#folder') !== null", "the screen loaded");
  {
    const lines = readFileSync(script, "utf8").split(/\r?\n/);
    for (const [index, raw] of lines.entries()) {
      const line = raw.trim().replaceAll("{work}", work);
      if (!line || line.startsWith("#")) continue;
      if (line === "quit") break;
      const answer = await page.evaluate(`window.__forge.command(${JSON.stringify(line)})`);
      if (answer.error) throw new Error(`${script}:${index + 1}: \`${line}\`: ${answer.error}`);
      if (line.startsWith("snapshot ")) {
        const picture = join(into, `${line.slice("snapshot ".length).trim()}.png`);
        await page.picture(picture);
        console.log(`window: picture ${picture}`);
      }
    }
    if (page.errors.length) throw new Error(`${script}: the screen reported errors:\n${page.errors.join("\n")}`);
  }
  console.log(`window: PASS ${basename(script)}`);
}

function serveScreen() {
  const server = createServer((request, response) => {
    const path = new URL(request.url, "http://x").pathname.slice(1) || "index.html";
    // A browser asks for an icon of its own accord; the app window does not.
    if (path === "favicon.ico") return void response.writeHead(204).end();
    // Only the files of the screen, which lie flat in dist/.
    if (!readdirSync(dist).includes(path)) return void response.writeHead(404).end();
    response.writeHead(200, { "content-type": types[extname(path)] }).end(readFileSync(join(dist, path)));
  });
  return new Promise((done) => server.listen(0, "127.0.0.1", () => done(server)));
}

/** One backend (a fresh window state) answering `page`. */
async function connectBackend(page) {
  const backend = spawn(program("forge-window-script"), ["--serve"], { cwd: root, stdio: ["pipe", "pipe", "inherit"] });
  const waiting = [];
  createInterface({ input: backend.stdout }).on("line", (line) => waiting.shift()(line));
  page.on("Runtime.bindingCalled", ({ payload }) => {
    const { id, line } = JSON.parse(payload);
    waiting.push((answer) => void page.evaluate(`window.__forgeReply(${id}, ${answer})`));
    // One command per line.
    backend.stdin.write(`${line.replaceAll(/[\r\n]+/g, " ")}\n`);
  });
  await page.send("Runtime.addBinding", { name: "__forgeBridge" });
  return backend;
}

async function inBrowser() {
  run("cargo", ["build", "--locked", "-p", "retreat_forge_window"]);
  run(process.execPath, [join("scripts", "window", "build_ui.mjs")]);
  // Without a screen first: it is quick and names a failing line best. Each script gets its own
  // work folder.
  for (const script of ownScripts()) {
    const work = mkdtempSync(join(tmpdir(), "retreat-forge-window-"));
    try {
      // It copies the fixtures itself.
      run(program("forge-window-script"), ["--work", work, script]);
    } finally {
      remove(work);
    }
  }
  const server = await serveScreen();
  const url = `http://127.0.0.1:${server.address().port}/`;
  try {
    for (const script of ownScripts()) {
      const work = makeWork();
      const browser = await headlessPage(url, windowSettings.width, windowSettings.height);
      const backend = await connectBackend(browser.page);
      try {
        await browser.page.send("Page.navigate", { url });
        await play(browser.page, script, work);
      } finally {
        await browser.close();
        // Ending its input makes the backend stop what it started, then leave.
        backend.stdin.end();
        await new Promise((done) => (backend.exitCode === null ? backend.on("exit", done) : done()));
        remove(work);
      }
    }
  } finally {
    server.close();
  }
}

function freePort() {
  return new Promise((done) => {
    const probe = createNetServer().listen(0, "127.0.0.1", () => {
      const { port } = probe.address();
      probe.close(() => done(port));
    });
  });
}

/** The files in `folder`'s games that processes keep writing, with their sizes. */
function heartbeats(folder) {
  return readdirSync(folder, { recursive: true })
    .filter((path) => basename(path).startsWith("heartbeat_"))
    .map((path) => `${path}: ${statSync(join(folder, path)).size}`);
}

/** Ends the window as `how` says and sees that nothing its job started goes on. */
async function endWindow(app, how, work) {
  const before = heartbeats(work);
  if (!before.length) throw new Error("the script left nothing running to check");
  // "close" asks the window to close, as its close button does; "kill" ends only the app's own
  // process, as a crash would.
  spawnSync("taskkill", ["/pid", String(app.pid), ...(how === "kill" ? ["/f"] : [])], { stdio: "ignore" });
  const ended = new Promise((done) => (app.exitCode === null && app.signalCode === null ? app.on("exit", () => done(true)) : done(true)));
  if (!(await Promise.race([ended, sleep(30_000).then(() => false)]))) throw new Error(`the window did not end after ${how}`);
  await sleep(1000);
  const first = heartbeats(work).join("\n");
  await sleep(2000);
  const second = heartbeats(work).join("\n");
  if (first !== second) throw new Error(`after ${how}, programs the window started still run:\n${first}\nthen\n${second}`);
  console.log(`window: PASS after ${how} nothing goes on (${before.length} heartbeats stopped)`);
}

/** Starts the real window, runs `script`, then ends it as `how` says (null: just ends it). */
async function onRealWindow(script, how) {
  const port = await freePort();
  const profile = mkdtempSync(join(tmpdir(), "retreat-forge-webview-"));
  const work = makeWork();
  const app = spawn(program("forge-app"), [], {
    cwd: root,
    stdio: "inherit",
    env: { ...process.env, WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${port}`, WEBVIEW2_USER_DATA_FOLDER: profile },
  });
  try {
    const page = await Page.attach(await pageOnPort(port));
    console.log(`window: the app started; its page is ${await page.evaluate("location.href")}`);
    await play(page, script, work);
    page.close();
    if (app.exitCode !== null) throw new Error(`the app ended during the check with code ${app.exitCode}`);
    if (how) await endWindow(app, how, work);
  } finally {
    // With the web view's processes (/T), which would otherwise keep its folder.
    spawnSync("taskkill", ["/pid", String(app.pid), "/t", "/f"], { stdio: "ignore" });
    await new Promise((done) => (app.exitCode === null && app.signalCode === null ? app.on("exit", done) : done()));
    remove(profile);
    remove(work);
  }
}

async function inApp() {
  if (process.platform !== "win32") throw new Error("--app drives WebView2, so it runs on Windows only");
  run("cargo", ["build", "--locked", "-p", "retreat_forge_app"]);
  for (const script of scriptsIn(join(scripts, "app"))) {
    if (basename(script).startsWith("close_")) {
      for (const how of ["close", "kill"]) await onRealWindow(script, how);
    } else {
      await onRealWindow(script, null);
    }
  }
}

try {
  const args = process.argv.slice(2);
  if (args.length > 1 || (args.length === 1 && args[0] !== "--app")) throw new Error("usage: node scripts/window/check.mjs [--app]");
  await (args.length ? inApp() : inBrowser());
  console.log("window: PASS");
} catch (error) {
  console.error(`window: FAIL: ${error.message}`);
  process.exit(1);
}

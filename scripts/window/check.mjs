#!/usr/bin/env node
// Checks the Forge window. Run from the repository root:
//
//   node scripts/window/check.mjs          every script of scripts/verify/window/: without a screen
//                                          (as `cargo test` does), then on the real screen files in
//                                          a headless browser, with pictures
//   node scripts/window/check.mjs --app    starts the real desktop window and drives it with
//                                          scripts/verify/window/app/ (Windows; a window shows up)
//
// Pictures: target/snapshots/window/<script>/<snapshot name>.png - open them. In the browser the
// screen talks to the same backend as in the app (forge-window-script --serve). The app is driven
// through WebView2's debugging port. Every script line goes through `window.__forge.command`.
import { spawn, spawnSync } from "node:child_process";
import { mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync } from "node:fs";
import { createServer } from "node:http";
import { createServer as createNetServer } from "node:net";
import { tmpdir } from "node:os";
import { basename, dirname, extname, join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";
import { headlessPage, Page, pageOnPort } from "./browser.mjs";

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

/** Runs one script on a page that shows the window's screen. */
async function play(page, script) {
  const name = basename(script, ".forge");
  const work = mkdtempSync(join(tmpdir(), "retreat-forge-window-"));
  const into = join(pictures, name);
  rmSync(into, { recursive: true, force: true });
  mkdirSync(into, { recursive: true });
  await page.until("Boolean(window.__forge) && document.querySelector('#folder') !== null", "the screen loaded");
  try {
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
  } finally {
    rmSync(work, { recursive: true, force: true });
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
  for (const script of scriptsIn(scripts)) {
    const work = mkdtempSync(join(tmpdir(), "retreat-forge-window-"));
    try {
      run(program("forge-window-script"), ["--work", work, script]);
    } finally {
      rmSync(work, { recursive: true, force: true });
    }
  }
  const server = await serveScreen();
  const url = `http://127.0.0.1:${server.address().port}/`;
  try {
    for (const script of scriptsIn(scripts)) {
      const browser = await headlessPage(url, windowSettings.width, windowSettings.height);
      const backend = await connectBackend(browser.page);
      try {
        await browser.page.send("Page.navigate", { url });
        await play(browser.page, script);
      } finally {
        await browser.close();
        backend.kill();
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

async function inApp() {
  if (process.platform !== "win32") throw new Error("--app drives WebView2, so it runs on Windows only");
  run("cargo", ["build", "--locked", "-p", "retreat_forge_app"]);
  for (const script of scriptsIn(join(scripts, "app"))) {
    const port = await freePort();
    const profile = mkdtempSync(join(tmpdir(), "retreat-forge-webview-"));
    const app = spawn(program("forge-app"), [], {
      cwd: root,
      stdio: "inherit",
      env: { ...process.env, WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${port}`, WEBVIEW2_USER_DATA_FOLDER: profile },
    });
    try {
      const page = await Page.attach(await pageOnPort(port));
      console.log(`window: the app started; its page is ${await page.evaluate("location.href")}`);
      await play(page, script);
      page.close();
      if (app.exitCode !== null) throw new Error(`the app ended during the check with code ${app.exitCode}`);
    } finally {
      // With the web view's processes (/T), which would otherwise keep its folder.
      spawnSync("taskkill", ["/pid", String(app.pid), "/t", "/f"], { stdio: "ignore" });
      await new Promise((done) => (app.exitCode === null && app.signalCode === null ? app.on("exit", done) : done()));
      try {
        // They let go of the folder a moment after they are gone.
        rmSync(profile, { recursive: true, force: true, maxRetries: 40, retryDelay: 250 });
      } catch (error) {
        console.warn(`window: left the temporary folder ${profile} behind (${error.code})`);
      }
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

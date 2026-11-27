// The little of the Chrome DevTools Protocol the window checks need: attach to a page, run
// JavaScript in it, take pictures. No packages.
import { spawn } from "node:child_process";
import { existsSync, mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

export const sleep = (ms) => new Promise((done) => setTimeout(done, ms));

/** One page, over its DevTools WebSocket. */
export class Page {
  #socket;
  #sent = 0;
  #waiting = new Map();
  #listeners = new Map();
  /** Errors the page reported. */
  errors = [];

  static async attach(url) {
    const page = new Page();
    page.#socket = new WebSocket(url);
    await new Promise((done, fail) => {
      page.#socket.onopen = done;
      page.#socket.onerror = () => fail(new Error(`cannot connect to the page at ${url}`));
    });
    page.#socket.onmessage = ({ data }) => page.#receive(JSON.parse(data));
    page.on("Runtime.exceptionThrown", ({ exceptionDetails }) => page.errors.push(exceptionDetails.exception?.description ?? exceptionDetails.text));
    page.on("Log.entryAdded", ({ entry }) => entry.level === "error" && page.errors.push(entry.text));
    await page.send("Runtime.enable");
    await page.send("Log.enable");
    await page.send("Page.enable");
    return page;
  }

  #receive(message) {
    if (message.id === undefined) {
      this.#listeners.get(message.method)?.(message.params);
      return;
    }
    const { done, fail } = this.#waiting.get(message.id);
    this.#waiting.delete(message.id);
    if (message.error) fail(new Error(message.error.message));
    else done(message.result);
  }

  on(method, listener) {
    this.#listeners.set(method, listener);
  }

  send(method, params = {}) {
    const id = ++this.#sent;
    this.#socket.send(JSON.stringify({ id, method, params }));
    return new Promise((done, fail) => this.#waiting.set(id, { done, fail }));
  }

  async evaluate(expression) {
    const { result, exceptionDetails } = await this.send("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true });
    if (exceptionDetails) throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);
    return result.value;
  }

  async until(expression, what, seconds = 30) {
    for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(100)) {
      if (await this.evaluate(expression)) return;
    }
    throw new Error(`the page did not get to: ${what}${this.errors.length ? `\n${this.errors.join("\n")}` : ""}`);
  }

  /** A picture of the whole page, however tall it is. */
  async picture(path) {
    const { cssContentSize, cssLayoutViewport } = await this.send("Page.getLayoutMetrics");
    const height = Math.max(cssContentSize.height, cssLayoutViewport.clientHeight);
    const clip = { x: 0, y: 0, width: cssLayoutViewport.clientWidth, height, scale: 1 };
    const { data } = await this.send("Page.captureScreenshot", { format: "png", captureBeyondViewport: true, clip });
    writeFileSync(path, Buffer.from(data, "base64"));
  }

  close() {
    this.#socket.close();
  }
}

/** The DevTools address of the first page listed on `port`, waiting for it to appear. */
export async function pageOnPort(port, seconds = 60) {
  for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(200)) {
    try {
      const listed = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
      const page = listed.find((target) => target.type === "page" && !target.url.startsWith("about:"));
      if (page) return page.webSocketDebuggerUrl;
    } catch {
      // Not listening yet.
    }
  }
  throw new Error(`no page appeared on debugging port ${port}`);
}

function findBrowser() {
  const found = [
    process.env.RETREAT_BROWSER,
    "C:/Program Files/Google/Chrome/Application/chrome.exe",
    "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
    "/usr/bin/google-chrome",
    "/usr/bin/chromium",
    "/usr/bin/chromium-browser",
    "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
  ].find((candidate) => candidate && existsSync(candidate));
  if (!found) throw new Error("no Chrome, Chromium or Edge found; set RETREAT_BROWSER=<path to the browser>");
  return found;
}

/** A headless browser showing `url` at `width` x `height`: `{ page, close }`. */
export async function headlessPage(url, width, height) {
  const profile = mkdtempSync(join(tmpdir(), "retreat-forge-browser-"));
  const browser = spawn(findBrowser(), [
    "--headless=new",
    "--remote-debugging-port=0",
    `--user-data-dir=${profile}`,
    `--window-size=${width},${height}`,
    "--no-first-run",
    "--no-default-browser-check",
    "about:blank",
  ]);
  const port = await new Promise((done, fail) => {
    let output = "";
    browser.stderr.on("data", (chunk) => {
      output += chunk;
      const match = output.match(/DevTools listening on ws:\/\/[^:]+:(\d+)\//);
      if (match) done(match[1]);
    });
    browser.on("exit", () => fail(new Error(`the browser ended at once:\n${output}`)));
  });
  const target = await (await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, { method: "PUT" })).json();
  const page = await Page.attach(target.webSocketDebuggerUrl);
  await page.send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 1, mobile: false });
  return {
    page,
    url,
    async close() {
      page.close();
      browser.kill();
      await new Promise((done) => (browser.exitCode === null ? browser.on("exit", done) : done()));
      rmSync(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
    },
  };
}

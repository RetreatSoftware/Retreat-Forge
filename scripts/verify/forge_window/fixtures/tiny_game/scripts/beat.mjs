// A stand-in process of a fixture game: adds to heartbeat_<role>.txt ten times a second, for at most two minutes, so that a
// script can tell whether it still runs (assert.still) and a leaked one ends by itself.
import { spawn } from "node:child_process";
import { appendFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

export function beat(role) {
  let left = 1200;
  const timer = setInterval(() => {
    appendFileSync(`heartbeat_${role}.txt`, ".");
    if (--left === 0) clearInterval(timer);
  }, 100);
}

/** Beats as `role` and starts a child that beats as `<role>_child`. */
export function beatWithChild(role) {
  spawn(process.execPath, [fileURLToPath(import.meta.url), `${role}_child`], { stdio: "ignore", windowsHide: true });
  beat(role);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const role = process.argv[2] ?? "game";
  if (role.endsWith("_child")) beat(role);
  else beatWithChild(role);
}

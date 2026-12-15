// Test stand-in for a game: writes a heartbeat file while it runs and starts a child that does the same, so a test can
// see whether the whole tree was ended. Usage: node tree.mjs <folder> [exit]   (`exit`: this program ends at once,
// leaving the child running)
import { spawn } from "node:child_process";
import { appendFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

const [folder, mode] = process.argv.slice(2);
if (mode === "child") {
  setInterval(() => appendFileSync(join(folder, "heartbeat_child.txt"), "."), 50);
} else {
  spawn(process.execPath, [fileURLToPath(import.meta.url), folder, "child"], { stdio: "ignore", windowsHide: true });
  console.log("tree: started");
  console.error("tree: an error line");
  if (mode === "exit") {
    process.exit(3);
  }
  setInterval(() => appendFileSync(join(folder, "heartbeat_parent.txt"), "."), 50);
}

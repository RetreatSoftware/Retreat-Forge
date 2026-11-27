// A stand-in for a game's packaging script (the template's scripts/package.mjs): makes a small
// package folder in a moment and prints the lines the window reads.
//   node scripts/package.mjs [--out <folder>]
import { mkdirSync, writeFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const asked = process.argv.indexOf("--out");
const out = asked === -1 ? join(root, "dist") : resolve(process.argv[asked + 1]);
console.log("package: 1 of 1: the folder");
mkdirSync(join(out, "web"), { recursive: true });
writeFileSync(join(out, "web", "index.html"), "<p>stand-in</p>\n");
writeFileSync(join(out, "start-server.bat"), "@echo off\r\necho stand-in server\r\n");
writeFileSync(join(out, "retreat-package.json"), "{\"game\": \"Package Game\"}\n");
console.log(`package: folder: ${out}`);
console.log("package: done: players download 0.1 MB (0.2 MB unpacked)");

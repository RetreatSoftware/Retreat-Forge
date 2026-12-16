// Stand-in for the build tool.
import { mkdirSync, writeFileSync } from "node:fs";

console.log("[1/2] Building CXX object tiny.cpp.obj");
console.log("[2/2] Linking CXX executable app\\tiny_game.exe");
mkdirSync("game/build/native-debug", { recursive: true });
writeFileSync("game/build/native-debug/built.txt", "built\n");

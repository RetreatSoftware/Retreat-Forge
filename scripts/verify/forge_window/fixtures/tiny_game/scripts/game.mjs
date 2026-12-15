// Stand-in for the game's `play`: "builds", says it starts the game and runs like one.
import { beatWithChild } from "./beat.mjs";

console.log("[1/1] Linking CXX executable app\\tiny_game.exe");
console.log("game: C:/games/tiny_game/tiny_game.exe");
console.log("tiny game running as game");
beatWithChild("game");

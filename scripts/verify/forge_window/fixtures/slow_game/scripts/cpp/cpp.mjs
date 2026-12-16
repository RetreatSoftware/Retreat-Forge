// Stand-in for a build that takes long: it and its child keep writing a heartbeat into the project folder.
import { beatWithChild } from "../beat.mjs";

console.log("[1/400] Building CXX object slow.cpp.obj");
beatWithChild("build");

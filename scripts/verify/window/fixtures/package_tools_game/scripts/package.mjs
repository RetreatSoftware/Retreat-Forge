// A stand-in for a game's packaging script on a computer that lacks its tools: it says what to
// install, in the template script's words, and builds nothing.
console.error(
  "package: packaging needs more tools. Run these in a terminal, then package again:\n" +
    "rustup target add wasm32-unknown-unknown\n" +
    "cargo install wasm-opt --locked",
);
process.exit(1);

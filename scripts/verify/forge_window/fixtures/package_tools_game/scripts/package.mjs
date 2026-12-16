// A stand-in for a packaging script on a computer that lacks its tools: it says what to install and builds nothing.
console.error(
  "package: packaging needs more tools. Run these in a terminal, then package again:\n" +
    "emsdk install 6.0.6\n" +
    "winget install binaryen",
);
process.exit(1);

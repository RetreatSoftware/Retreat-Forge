// Stand-in for a build whose code does not compile.
console.log("[1/2] Building CXX object main.cpp.obj");
console.error("FAILED: main.cpp.obj");
console.error("C:/game/main.cpp(2,24): error: cannot initialize a variable of type 'int' with an lvalue of type 'const char[5]'");
console.error("ninja: build stopped: subcommand failed.");
process.exit(1);

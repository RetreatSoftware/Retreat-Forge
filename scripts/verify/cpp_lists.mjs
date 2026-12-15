// The C++ lists of the gate list (`all.mjs`): what a C++ task adds to. In their own file so that adding a library
// is not a Rust input (the engine's `scripts/checks/rust_inputs.mjs`).

/** C++ simulation code: it may not call libm (gate `cpp_libm`). The generator runs no simulation. */
export const CPP_SIMULATION_FOLDERS = [];

/** C++ paths where a change can alter simulation bits: none here (project generation only). */
export const CPP_SIMULATION_MATH = [];

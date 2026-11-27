//! Builds the screen files (`ui/` into `ui/dist/`, which Tauri puts into the program) and then
//! runs Tauri's own build step. Done here so that every `cargo` command is right and the window can
//! never show an old screen. Needs Node and npm.

use std::process::Command;

fn main() {
    for path in [
        "ui/src",
        "ui/index.html",
        "ui/style.css",
        "ui/tsconfig.json",
        "ui/package-lock.json",
        "../../scripts/window/build_ui.mjs",
    ] {
        println!("cargo:rerun-if-changed={path}");
    }
    let status = Command::new("node")
        .arg("../../scripts/window/build_ui.mjs")
        .status()
        .unwrap_or_else(|error| panic!("cannot run `node` ({error}); install Node"));
    assert!(
        status.success(),
        "building the screen files failed; the messages are above"
    );
    tauri_build::build();
}

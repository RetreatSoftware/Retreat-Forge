//! What output means: progress, addresses, why something failed, and which browser tools lack.

use retreat_forge_window::explain::explain;
use retreat_forge_window::lan_tools::{Found, missing, pinned_bindgen};
use retreat_forge_window::output::{
    cargo_progress, package_folder, package_sizes, plain, served_address,
};

#[test]
fn progress_is_read_from_cargos_line() {
    let line = plain("    Building [=====>          ] 12/345: serde, bevy_ecs(build)\u{1b}[K");
    let progress = cargo_progress(&line).expect("progress");
    assert_eq!((progress.done, progress.total), (12, 345));
    assert_eq!(progress.what, "serde, bevy_ecs(build)");
    assert_eq!(cargo_progress("   Compiling serde v1.0.0"), None);
}

#[test]
fn the_servers_addresses_are_found() {
    let found = served_address("retreat-web: players on this network open https://192.0.2.7:8443/");
    assert_eq!(
        found.as_deref(),
        Some("Other devices on your network: https://192.0.2.7:8443/")
    );
    let own = served_address("retreat-web: on this computer: https://localhost:8443/");
    assert_eq!(
        own.as_deref(),
        Some("This computer: https://localhost:8443/")
    );
    assert_eq!(
        served_address("play-lan: When it prints \"players on this network open https://...\":"),
        None
    );
}

#[test]
fn failures_are_explained() {
    let log = |lines: &[&str]| -> Vec<String> { lines.iter().map(|l| l.to_string()).collect() };
    let said = |lines: &[&str]| explain("cargo build --locked", Some(101), &log(lines));
    assert!(said(&["error: failed to fetch `https://github.com/x`"]).contains("internet"));
    assert!(said(&["error: linker `link.exe` not found"]).contains("Build Tools"));
    assert!(
        said(&[
            "error: failed to remove file `game.exe`",
            "Access is denied."
        ])
        .contains("still running")
    );
    assert!(
        said(&["play: the server did not start listening on port 5000"]).contains("another")
            || said(&["play: the server did not start listening on port 5000"]).contains("Another")
    );
    let compile = said(&[
        "error[E0308]: mismatched types",
        "error: could not compile `g`",
    ]);
    assert!(
        compile.contains("does not compile") && compile.contains("E0308"),
        "{compile}"
    );
    let unknown = said(&["something odd"]);
    assert!(
        unknown.contains("`cargo build --locked` failed (code 101)"),
        "{unknown}"
    );
}

#[test]
fn missing_browser_tools_come_with_their_commands() {
    let lock = "[[package]]\nname = \"wasm-bindgen\"\nversion = \"0.2.130\"\n";
    assert_eq!(pinned_bindgen(lock), Some("0.2.130"));
    let ready = Found {
        node: true,
        targets: Some("wasm32-unknown-unknown\nx86_64-pc-windows-msvc\n".to_string()),
        bindgen: Some("wasm-bindgen 0.2.130\n".to_string()),
    };
    assert!(missing(&ready, "0.2.130").is_empty());
    let bare = Found {
        node: false,
        targets: Some("x86_64-pc-windows-msvc\n".to_string()),
        bindgen: None,
    };
    let all = missing(&bare, "0.2.130").join("\n");
    for part in [
        "nodejs.org",
        "rustup target add wasm32-unknown-unknown",
        "cargo install wasm-bindgen-cli --version 0.2.130 --locked",
    ] {
        assert!(all.contains(part), "{all}");
    }
    let old = Found {
        bindgen: Some("wasm-bindgen 0.2.90".to_string()),
        ..ready
    };
    assert!(missing(&old, "0.2.130")[0].contains("is version 0.2.90"));
}

#[test]
fn missing_packaging_tools_are_passed_on_with_their_commands() {
    let log: Vec<String> = [
        "package: packaging needs more tools. Run these in a terminal, then package again:",
        "rustup target add x86_64-pc-windows-msvc",
        "cargo install wasm-opt --locked",
    ]
    .iter()
    .map(|line| line.to_string())
    .collect();
    let said = explain("node scripts/package.mjs", Some(1), &log);
    assert!(said.starts_with("Packaging needs more tools."), "{said}");
    assert!(said.contains("press Package again"), "{said}");
    assert!(
        said.ends_with("rustup target add x86_64-pc-windows-msvc\ncargo install wasm-opt --locked"),
        "{said}"
    );
}

#[test]
fn the_package_folder_and_sizes_are_read() {
    let folder = package_folder("package: folder: C:\\games\\my game\\dist");
    assert_eq!(folder.as_deref(), Some("C:\\games\\my game\\dist"));
    let sizes = package_sizes("package: done: players download 9.1 MB (30.2 MB unpacked)");
    assert_eq!(
        sizes.as_deref(),
        Some("players download 9.1 MB (30.2 MB unpacked)")
    );
    assert_eq!(package_folder("package: 3 of 3: the folder"), None);
    assert_eq!(package_sizes("package: folder: x"), None);
}

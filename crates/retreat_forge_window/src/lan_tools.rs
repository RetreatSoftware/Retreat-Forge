//! What playing in browsers needs besides building the game natively, checked before it starts so
//! that the window can say what to install. Forge installs nothing itself.

use retreat_forge::ForgeError;
use std::path::Path;
use std::process::Command;

const TARGET: &str = "wasm32-unknown-unknown";

/// What the computer has.
#[derive(Debug, Default)]
pub struct Found {
    pub node: bool,
    /// `rustup target list --installed`; `None`: rustup did not answer.
    pub targets: Option<String>,
    /// `wasm-bindgen --version`; `None`: not installed.
    pub bindgen: Option<String>,
}

/// The `wasm-bindgen` version the project's `Cargo.lock` pins: the tool must have the same.
pub fn pinned_bindgen(lock: &str) -> Option<&str> {
    let mut lines = lock.lines();
    lines.find(|line| line.trim() == "name = \"wasm-bindgen\"")?;
    lines
        .next()?
        .trim()
        .strip_prefix("version = \"")?
        .strip_suffix('"')
}

/// Each missing thing with the command that adds it. Pure.
pub fn missing(found: &Found, wanted_bindgen: &str) -> Vec<String> {
    let mut missing = Vec::new();
    if !found.node {
        missing.push("Node is missing: install it from https://nodejs.org".to_string());
    }
    // Without rustup (a Rust installed another way) the target cannot be asked about; the build
    // says so itself.
    if let Some(targets) = &found.targets
        && !targets.lines().any(|line| line.trim() == TARGET)
    {
        missing.push(format!(
            "Rust cannot build for browsers yet. Run:\nrustup target add {TARGET}"
        ));
    }
    let installed = found
        .bindgen
        .as_deref()
        .and_then(|answer| answer.split_whitespace().nth(1));
    if installed != Some(wanted_bindgen) {
        let has = installed.map_or_else(
            || "is missing".to_string(),
            |version| format!("is version {version}"),
        );
        missing.push(format!(
            "The tool wasm-bindgen {has}; this game needs {wanted_bindgen}. Run:\n\
             cargo install wasm-bindgen-cli --version {wanted_bindgen} --locked"
        ));
    }
    missing
}

/// What `program` answers, when it runs and succeeds.
fn answer(program: &str, arguments: &[&str]) -> Option<String> {
    let mut command = Command::new(program);
    command.args(arguments);
    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        // No console window of its own beside the app.
        command.creation_flags(0x0800_0000);
    }
    let output = command.output().ok()?;
    output
        .status
        .success()
        .then(|| String::from_utf8_lossy(&output.stdout).into_owned())
}

/// Refuses, with what to do, when the project cannot be built for browsers here.
pub(crate) fn check(folder: &Path) -> Result<(), ForgeError> {
    let path = folder.join("Cargo.lock");
    let lock = std::fs::read_to_string(&path)
        .map_err(|error| ForgeError::new(format!("cannot read {} ({error})", path.display())))?;
    let wanted = pinned_bindgen(&lock).ok_or_else(|| {
        ForgeError::new(format!(
            "{} names no wasm-bindgen, so the game cannot be built for browsers",
            path.display()
        ))
    })?;
    let found = Found {
        node: answer("node", &["--version"]).is_some(),
        targets: answer("rustup", &["target", "list", "--installed"]),
        bindgen: answer("wasm-bindgen", &["--version"]),
    };
    let missing = missing(&found, wanted);
    if missing.is_empty() {
        return Ok(());
    }
    Err(ForgeError::new(format!(
        "Playing in browsers needs more tools. Install them in a terminal, then press Play again.\n\n{}",
        missing.join("\n\n")
    )))
}

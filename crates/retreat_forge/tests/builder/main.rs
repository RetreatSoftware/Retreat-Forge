//! The builder against the real template: Retreat-Arena cloned next to this repository (or the
//! folder named by `RETREAT_TEMPLATE`). Nothing is compiled; Cargo only reads dependencies, which
//! needs a network connection the first time.

mod names;
mod play;
mod projects;
mod refusals;

use retreat_forge::Template;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU32, Ordering};

pub fn template_folder() -> PathBuf {
    std::env::var_os("RETREAT_TEMPLATE").map_or_else(
        || Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../Retreat-Arena"),
        PathBuf::from,
    )
}

pub fn template() -> Template {
    Template::load(&template_folder())
        .unwrap_or_else(|error| panic!("these tests need the template: {error}"))
}

pub fn pairs(choices: &[(&str, &str)]) -> Vec<(String, String)> {
    choices
        .iter()
        .map(|(option, choice)| (option.to_string(), choice.to_string()))
        .collect()
}

/// A folder of its own under the system's temporary directory, removed when dropped.
pub struct Scratch(pub PathBuf);

impl Scratch {
    pub fn fresh() -> Self {
        static COUNT: AtomicU32 = AtomicU32::new(0);
        let folder = std::env::temp_dir().join(format!(
            "retreat-forge-test-{}-{}",
            std::process::id(),
            COUNT.fetch_add(1, Ordering::Relaxed)
        ));
        let _ = std::fs::remove_dir_all(&folder);
        std::fs::create_dir_all(&folder).expect("a temporary folder");
        Self(folder)
    }
}

impl Drop for Scratch {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

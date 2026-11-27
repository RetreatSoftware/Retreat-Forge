//! Every window script passes without a window.

use crate::Scratch;
use retreat_forge_window::{Session, prepare_work, run_script};
use std::path::{Path, PathBuf};

/// The scripts of one folder, each on a fresh window with a fresh copy of the fixtures.
fn run_all(folder: &Path) {
    let mut found = 0;
    for entry in std::fs::read_dir(folder).expect("the script folder") {
        let path = entry.expect("a script").path();
        if path
            .extension()
            .is_none_or(|extension| extension != "forge")
        {
            continue;
        }
        let scratch = Scratch::fresh();
        prepare_work(&scripts_folder().join("fixtures"), &scratch.0).expect("the fixtures");
        let text = std::fs::read_to_string(&path).expect("a readable script");
        let name = path.display().to_string();
        let session = Session::new(None);
        let result = run_script(&session, &name, &text, &scratch.0);
        session.shutdown();
        result.unwrap_or_else(|error| panic!("{error}"));
        found += 1;
    }
    assert!(found > 0, "no scripts in {}", folder.display());
}

fn scripts_folder() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../scripts/verify/window")
}

#[test]
fn every_window_script_passes() {
    run_all(&scripts_folder());
}

#[cfg(windows)]
#[test]
fn every_windows_only_window_script_passes() {
    run_all(&scripts_folder().join("windows"));
}

#[test]
fn a_failing_line_is_named() {
    let scratch = Scratch::fresh();
    let error = run_script(
        &Session::new(None),
        "wrong.forge",
        "# comment\nassert.can_create true\n",
        &scratch.0,
    )
    .unwrap_err();
    assert!(error.0.starts_with("wrong.forge:2:"), "{error}");
}

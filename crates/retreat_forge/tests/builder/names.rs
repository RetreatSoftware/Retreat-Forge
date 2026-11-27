//! Project names and the lock file.

use retreat_forge::{ProjectName, rewrite_lock};
use std::path::Path;

#[test]
fn a_name_comes_from_the_folder_or_the_request() {
    let name = ProjectName::for_project(None, Path::new("games/My Fox-Arena")).unwrap();
    assert_eq!(
        (name.package.as_str(), name.title.as_str()),
        ("my_fox_arena", "My Fox Arena")
    );
    let asked = ProjectName::for_project(Some("duel"), Path::new("anything")).unwrap();
    assert_eq!(asked.package, "duel");
}

#[test]
fn a_name_cargo_cannot_use_is_refused_with_what_to_do() {
    for bad in ["", "2fast", "caça", "a/b", "test", "bevy", "retreat_engine"] {
        let error = ProjectName::for_project(Some(bad), Path::new("x")).unwrap_err();
        assert!(error.0.contains("another name"), "{bad}: {error}");
    }
}

const LOCK: &str = "# generated\nversion = 4\n\n[[package]]\nname = \"alpha\"\nversion = \"1.0.0\"\n\n\
[[package]]\nname = \"game\"\nversion = \"0.1.0\"\ndependencies = [\n \"alpha\",\n \"extra\",\n]\n\n\
[[package]]\nname = \"extra\"\nversion = \"0.1.0\"\ndependencies = [\n \"alpha\",\n]\n\n\
[[package]]\nname = \"zeta\"\nversion = \"1.0.0\"\n";

#[test]
fn the_lock_loses_left_out_packages_and_sorts_the_renamed_one() {
    let lock = rewrite_lock(&LOCK.replace('\n', "\r\n"), &["extra"], "game", "zz_game").unwrap();
    assert_eq!(
        lock,
        "# generated\nversion = 4\n\n[[package]]\nname = \"alpha\"\nversion = \"1.0.0\"\n\n\
[[package]]\nname = \"zeta\"\nversion = \"1.0.0\"\n\n\
[[package]]\nname = \"zz_game\"\nversion = \"0.1.0\"\ndependencies = [\n \"alpha\",\n]\n"
    );
}

#[test]
fn a_name_a_dependency_has_is_refused() {
    let error = rewrite_lock(LOCK, &[], "game", "zeta").unwrap_err();
    assert!(error.0.contains("another name"), "{error}");
}

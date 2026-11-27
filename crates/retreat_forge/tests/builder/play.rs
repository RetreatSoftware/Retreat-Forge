//! How a project is started.

use crate::Scratch;
use retreat_forge::{PACKAGE_SCRIPT, PROJECT_FILE, PlayMode, package_invocation, play_invocation};
use std::path::Path;

fn project() -> Scratch {
    let scratch = Scratch::fresh();
    for file in [PROJECT_FILE, "play.bat", "play-lan.bat"] {
        std::fs::write(scratch.0.join(file), "").unwrap();
    }
    scratch
}

#[test]
fn alone_runs_cargo_and_passes_the_game_its_arguments() {
    let project = project();
    let mode = PlayMode::Alone {
        game_arguments: vec!["--headless".to_string()],
    };
    let invocation = play_invocation(&project.0, &mode, false).unwrap();
    assert_eq!(invocation.program, "cargo");
    assert_eq!(
        invocation.arguments,
        ["run", "--locked", "--", "--headless"]
    );
}

#[test]
fn local_and_lan_start_the_projects_own_scripts() {
    let project = project();
    let local = play_invocation(&project.0, &PlayMode::Local { port: None }, true).unwrap();
    assert_eq!(local.program, "cmd");
    assert_eq!(local.arguments, ["/C", ".\\play.bat"]);
    let lan = PlayMode::Lan {
        port: Some(5001),
        web_port: Some(9443),
        address: Some("192.168.1.20".to_string()),
    };
    assert_eq!(
        play_invocation(&project.0, &lan, true).unwrap().arguments,
        [
            "/C",
            ".\\play-lan.bat",
            "-Port",
            "5001",
            "-WebPort",
            "9443",
            "-LanAddress",
            "192.168.1.20"
        ]
    );
}

#[test]
fn packaging_runs_the_projects_own_script() {
    let project = project();
    std::fs::create_dir_all(project.0.join("scripts")).unwrap();
    std::fs::write(project.0.join(PACKAGE_SCRIPT), "").unwrap();
    let default = package_invocation(&project.0, None, true).unwrap();
    assert_eq!(default.program, "node");
    assert_eq!(default.arguments, ["scripts/package.mjs"]);
    let elsewhere = Path::new("D:\\for players");
    let asked = package_invocation(&project.0, Some(elsewhere), true).unwrap();
    assert_eq!(
        asked.arguments,
        ["scripts/package.mjs", "--out", "D:\\for players"]
    );
}

#[test]
fn what_cannot_be_packaged_is_explained() {
    let project = project();
    let error = package_invocation(&project.0, None, true).unwrap_err();
    assert!(error.0.contains("create the game again"), "{error}");
    std::fs::create_dir_all(project.0.join("scripts")).unwrap();
    std::fs::write(project.0.join(PACKAGE_SCRIPT), "").unwrap();
    let error = package_invocation(&project.0, None, false).unwrap_err();
    assert!(error.0.contains("Windows only"), "{error}");
    let empty = Scratch::fresh();
    let error = package_invocation(&empty.0, None, true).unwrap_err();
    assert!(error.0.contains("not a game made with Forge"), "{error}");
}

#[test]
fn what_cannot_start_is_explained() {
    let project = project();
    let local = PlayMode::Local { port: None };
    let error = play_invocation(&project.0, &local, false).unwrap_err();
    assert!(error.0.contains("Windows only"), "{error}");
    let sly = PlayMode::Lan {
        port: None,
        web_port: None,
        address: Some("x&del".to_string()),
    };
    assert!(play_invocation(&project.0, &sly, true).is_err());
    std::fs::remove_file(project.0.join("play.bat")).unwrap();
    let error = play_invocation(&project.0, &local, true).unwrap_err();
    assert!(error.0.contains("play.bat"), "{error}");
    let empty = Scratch::fresh();
    let error = play_invocation(&empty.0, &local, true).unwrap_err();
    assert!(error.0.contains("not a game made with Forge"), "{error}");
}

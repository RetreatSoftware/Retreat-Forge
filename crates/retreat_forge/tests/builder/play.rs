//! How a project is started.

use crate::Scratch;
use retreat_forge::{PROJECT_FILE, PlayMode, play_invocation};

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

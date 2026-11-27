//! The screen follows the template, the registry is complete, and failures are shown.

use crate::Scratch;
use retreat_forge_window::{COMMANDS, Session, parse_command};

#[test]
fn every_registered_command_parses() {
    for command in COMMANDS {
        // A stand-in for each argument in the usage: `true` suits every kind.
        let arguments = vec!["true"; command.arguments.split_whitespace().count()].join(" ");
        let line = format!("{} {arguments}", command.id);
        parse_command(&line).unwrap_or_else(|error| panic!("{line}: {error}"));
    }
}

#[test]
fn options_come_from_the_template_however_many_it_has() {
    let choice = r#"{"id": "a", "title": "The only one", "modules": []}"#;
    let option = |id: &str| {
        format!(r#"{{"id": "{id}", "title": "{id}", "default": "a", "choices": [{choice}]}}"#)
    };
    let template = format!(
        r#"{{"template": "t", "options": [{}, {}, {}], "optional_modules": [],
        "leave_out_a_module": {{"module_list_file": "", "module_list_lines": [],
        "dependency_file": "", "dependency_line_start": ""}},
        "scripts": {{"directory": "", "needs_header": "", "without_header": ""}}}}"#,
        option("one"),
        option("two"),
        option("three")
    );
    let scratch = Scratch::fresh();
    std::fs::write(scratch.0.join("template.json"), template).unwrap();
    let view = Session::new(Some(scratch.0.clone()))
        .dispatch("view.get")
        .view;
    let ids: Vec<&str> = view.options.iter().map(|found| found.id.as_str()).collect();
    assert_eq!(ids, ["one", "two", "three"]);
    assert!(view.options.iter().all(|found| found.choices[0].selected));
}

#[test]
fn a_refused_command_changes_nothing_and_says_why() {
    let session = Session::new(None);
    let answer = session.dispatch("option.set items magic");
    let error = answer.error.expect("refused");
    assert!(error.contains("not a choice of `items`"), "{error}");
    assert_eq!(session.dispatch("assert.choice items loot").error, None);
    assert!(session.dispatch("nonsense").error.is_some());
    assert_eq!(
        session.dispatch("project.browse").pick_folder,
        Some("project.folder")
    );
    assert_eq!(
        session.dispatch("project.open_browse").pick_folder,
        Some("project.open")
    );
}

#[test]
fn a_failed_creation_says_why_and_may_be_tried_again() {
    let scratch = Scratch::fresh();
    let folder = scratch.0.join("game");
    let session = Session::new(None);
    session.dispatch(&format!("project.folder {}", folder.display()));
    session.dispatch("job.hold");
    assert_eq!(session.dispatch("project.create").error, None);
    let refused = session.dispatch("option.set rockets off").error;
    assert!(refused.expect("busy").contains("wait until"));
    // The folder fills up between the check and the creation.
    std::fs::create_dir_all(&folder).unwrap();
    std::fs::write(folder.join("mine.txt"), "mine").unwrap();
    assert_eq!(session.dispatch("project.open_browse").pick_folder, None);
    session.dispatch("job.release");
    let view = session.dispatch("wait.idle").view;
    let problem = view.problems.create.expect("a reason");
    assert!(problem.contains("never overwrites"), "{problem}");
    assert!(!view.busy && view.created.is_none());
    std::fs::remove_file(folder.join("mine.txt")).unwrap();
    assert!(session.dispatch("view.get").view.can_create);
}

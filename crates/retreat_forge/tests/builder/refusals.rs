//! What cannot be done is explained, and nothing is written.

use crate::{Scratch, pairs, template, template_folder};
use retreat_forge::{CreateRequest, check_modules, create, load_catalog, select};
use semver::Version;
use std::path::Path;

fn refused(folder: &Path, template: &Path, choices: &[(&str, &str)]) -> String {
    create(&CreateRequest {
        template,
        folder,
        name: Some("game"),
        choices: &pairs(choices),
    })
    .expect_err("refused")
    .0
}

#[test]
fn every_wrong_choice_is_listed_and_nothing_is_written() {
    let scratch = Scratch::fresh();
    let folder = scratch.0.join("game");
    let message = refused(
        &folder,
        &template_folder(),
        &[
            ("weather", "rain"),
            ("items", "magic"),
            ("rockets", "on"),
            ("rockets", "off"),
        ],
    );
    for part in [
        "no option `weather`",
        "`magic` is not a choice of `items`; choose one of: none, inventory, loot",
        "`rockets` is set twice",
    ] {
        assert!(message.contains(part), "{message}");
    }
    assert!(!folder.exists());
}

#[test]
fn a_selection_missing_a_required_module_says_which() {
    let mut spec = template().spec;
    // A template that offered loot on its own.
    spec.options[1].choices[2].modules = vec!["loot".to_string()];
    let error = select(&spec, &pairs(&[])).unwrap_err();
    assert!(error.0.contains("`loot` needs `inventory`"), "{error}");
}

#[test]
fn modules_that_do_not_fit_the_engine_are_explained() {
    let template = template();
    let mut catalog = load_catalog(&template).unwrap();
    catalog.engine_api = Version::new(9, 0, 0);
    let selection = select(&template.spec, &[]).unwrap();
    let error = check_modules(&template, &selection, &catalog).unwrap_err();
    assert!(error.0.contains("needs engine_api"), "{error}");
}

#[test]
fn nothing_is_overwritten() {
    let scratch = Scratch::fresh();
    let kept = scratch.0.join("mine.txt");
    std::fs::write(&kept, "mine").unwrap();
    let message = refused(&scratch.0, &template_folder(), &[]);
    assert!(message.contains("never overwrites"), "{message}");
    assert_eq!(std::fs::read_to_string(&kept).unwrap(), "mine");
    assert_eq!(std::fs::read_dir(&scratch.0).unwrap().count(), 1);
    let message = refused(&kept, &template_folder(), &[]);
    assert!(message.contains("is a file"), "{message}");
    let inside = template_folder().join("a_project");
    let message = refused(&inside, &template_folder(), &[]);
    assert!(message.contains("inside the template"), "{message}");
    assert!(!inside.exists());
}

#[test]
fn a_missing_template_is_explained() {
    let scratch = Scratch::fresh();
    let folder = scratch.0.join("game");
    let message = refused(&folder, &scratch.0.join("nowhere"), &[]);
    assert!(message.contains("--template"), "{message}");
    assert!(!folder.exists());
}

/// A copy of the template without its build output and git history.
fn copy_template(from: &Path, to: &Path) {
    std::fs::create_dir_all(to).unwrap();
    for entry in std::fs::read_dir(from).unwrap() {
        let entry = entry.unwrap();
        let name = entry.file_name();
        if name == "target" || name == ".git" {
            continue;
        }
        if entry.path().is_dir() {
            copy_template(&entry.path(), &to.join(&name));
        } else {
            std::fs::copy(entry.path(), to.join(&name)).unwrap();
        }
    }
}

#[test]
fn a_template_that_disagrees_with_its_description_writes_nothing() {
    let scratch = Scratch::fresh();
    let copy = scratch.0.join("template");
    copy_template(&template_folder(), &copy);
    // The module list no longer has the line template.json says to remove.
    let list = copy.join("src/modules/mod.rs");
    let text = std::fs::read_to_string(&list).unwrap();
    std::fs::write(&list, text.replace("mod loot;", "mod loot; // moved")).unwrap();
    let folder = scratch.0.join("game");
    let message = refused(&folder, &copy, &[("items", "inventory")]);
    assert!(message.contains("disagree"), "{message}");
    assert!(!folder.exists());
    assert!(!scratch.0.join("game.forge-partial").exists());
}

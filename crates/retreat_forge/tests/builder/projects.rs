//! Every selection the template offers makes a complete project.

use crate::{Scratch, pairs, template, template_folder};
use retreat_forge::{
    CreateRequest, PROJECT_FILE, ProjectFiles, ProjectName, create, load_catalog, project_files,
    select,
};
use std::path::Path;
use std::process::Command;

/// Every choice of every option, as `--set` pairs.
fn every_choice() -> Vec<Vec<(String, String)>> {
    let mut all = vec![Vec::new()];
    for option in template().spec.options {
        let mut longer = Vec::new();
        for before in &all {
            for choice in &option.choices {
                let mut next: Vec<(String, String)> = before.clone();
                next.push((option.id.clone(), choice.id.clone()));
                longer.push(next);
            }
        }
        all = longer;
    }
    all
}

fn text<'a>(files: &'a ProjectFiles, path: &str) -> &'a str {
    std::str::from_utf8(&files[path]).expect("a text file")
}

#[test]
fn every_selection_has_only_its_modules_and_the_same_files_every_time() {
    let template = template();
    let catalog = load_catalog(&template).unwrap();
    let name = ProjectName::for_project(Some("my_game"), Path::new("x")).unwrap();
    let all = every_choice();
    assert_eq!(all.len(), 6);
    for choices in all {
        let selection = select(&template.spec, &choices).unwrap();
        let files = project_files(&template, &selection, &name, &catalog).unwrap();
        assert_eq!(
            files,
            project_files(&template, &selection, &name, &catalog).unwrap()
        );
        for left_out in [
            "template.json",
            ".github/workflows/ci.yml",
            "scripts/combinations/check.mjs",
        ] {
            assert!(!files.contains_key(left_out), "{choices:?}: {left_out}");
        }
        for module in &template.spec.optional_modules {
            let has = selection.has(&module.id);
            let in_folder = |path: &String| path.starts_with(&format!("{}/", module.directory));
            assert_eq!(
                files.keys().any(in_folder),
                has,
                "{choices:?}: {}",
                module.id
            );
            for path in ["Cargo.toml", "Cargo.lock"] {
                let named = text(&files, path).contains(&format!("{}\"", module.package))
                    || text(&files, path).contains(&format!("{} = ", module.package));
                assert_eq!(named, has, "{choices:?}: {path} and {}", module.id);
            }
        }
        for (path, bytes) in &files {
            let content = String::from_utf8_lossy(bytes);
            assert!(
                !content.contains("retreat_arena") && !content.contains("Retreat Arena"),
                "{choices:?}: {path} still has the template's name"
            );
        }
        assert!(text(&files, PROJECT_FILE).contains("\"modules_commit\": \""));
        // The network runner goes with its scripts.
        let all_modules = selection.modules.len() == template.spec.optional_modules.len();
        assert_eq!(
            files.contains_key("scripts/verify/network/run.mjs"),
            all_modules
        );
        assert_eq!(files.contains_key("scripts/verify/walk.cmds"), all_modules);
        assert!(files.contains_key("scripts/verify/match.cmds"));
        let guide = text(&files, "CLAUDE.md");
        assert!(
            guide.contains("--commands scripts/verify/match.cmds"),
            "{guide}"
        );
        // Every game can be packaged; the package check's player needs a server, so it is not
        // listed as a script that runs alone.
        assert!(files.contains_key("scripts/package.mjs"));
        assert!(files.contains_key("scripts/package_check/player.cmds"));
        assert!(text(&files, "README.md").contains("node scripts/package.mjs"));
        assert!(!guide.contains("package_check"), "{guide}");
        assert!(text(&files, ".gitignore").contains("/dist"));
    }
}

#[test]
fn a_created_project_is_one_cargo_accepts_with_its_lock_unchanged() {
    for choices in [pairs(&[]), pairs(&[("rockets", "off"), ("items", "none")])] {
        let scratch = Scratch::fresh();
        let folder = scratch.0.join("Fox Duel");
        // An empty folder is as good as a new one.
        std::fs::create_dir(&folder).unwrap();
        create(&CreateRequest {
            template: &template_folder(),
            folder: &folder,
            name: None,
            choices: &choices,
        })
        .unwrap();
        let output = Command::new("cargo")
            .args(["metadata", "--locked", "--format-version", "1"])
            .current_dir(&folder)
            .output()
            .unwrap();
        assert!(
            output.status.success(),
            "{choices:?}: {}",
            String::from_utf8_lossy(&output.stderr)
        );
        let manifest = std::fs::read_to_string(folder.join("Cargo.toml")).unwrap();
        assert!(manifest.contains("name = \"fox_duel\""));
        assert!(!scratch.0.join("Fox Duel.forge-partial").exists());
    }
}

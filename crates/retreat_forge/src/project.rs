//! The project's files: prepared in memory from the template, then written at once.

use crate::catalog::{Catalog, game_modules};
use crate::documents;
use crate::error::ForgeError;
use crate::lockfile::rewrite_lock;
use crate::name::ProjectName;
use crate::play::check_project;
use crate::selection::Selection;
use crate::template::Template;
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

/// Records what a project was made from.
pub const PROJECT_FILE: &str = "retreat-project.json";

/// What a project takes from the template; everything else there describes the template itself
/// (its CI, documents, `template.json`).
const COPIED: &[&str] = &[
    ".gitignore",
    "Cargo.lock",
    "Cargo.toml",
    "assets",
    "play-lan.bat",
    "play.bat",
    "scripts",
    "src",
];
/// Inside the copied folders, what only the template needs.
const NOT_COPIED: &[&str] = &["scripts/combinations"];

/// Files by their path in the project (`/` separated), in a fixed order.
pub type ProjectFiles = BTreeMap<String, Vec<u8>>;

/// The folder must be new or empty, and outside the template.
pub fn check_folder(folder: &Path, template: &Path) -> Result<(), ForgeError> {
    let shown = folder.display();
    if folder.is_file() {
        return Err(ForgeError::new(format!(
            "{shown} is a file; name a folder for the project"
        )));
    }
    if folder.is_dir() {
        let mut entries = fs::read_dir(folder)
            .map_err(|error| ForgeError::new(format!("cannot look into {shown}: {error}")))?;
        if entries.next().is_some() {
            return Err(ForgeError::new(format!(
                "{shown} is not empty, and Forge never overwrites; name a new or empty folder"
            )));
        }
    }
    let absolute = |path: &Path| std::path::absolute(path).unwrap_or_else(|_| path.to_path_buf());
    if absolute(folder).starts_with(absolute(template)) {
        return Err(ForgeError::new(format!(
            "{shown} is inside the template; create the project somewhere else"
        )));
    }
    Ok(())
}

/// Every file of `path` (a file or a folder) under the template, as relative paths.
fn collect(root: &Path, path: &str, into: &mut Vec<String>) -> Result<(), ForgeError> {
    if NOT_COPIED.contains(&path) {
        return Ok(());
    }
    let full = root.join(path);
    let failed = |error: std::io::Error| {
        ForgeError::new(format!(
            "cannot read the template's {}: {error}",
            full.display()
        ))
    };
    if full.is_dir() {
        for entry in fs::read_dir(&full).map_err(failed)? {
            let name = entry.map_err(failed)?.file_name();
            let name = name.to_str().ok_or_else(|| {
                ForgeError::new(format!(
                    "a file in {} has an unreadable name",
                    full.display()
                ))
            })?;
            collect(root, &format!("{path}/{name}"), into)?;
        }
    } else if full.is_file() {
        into.push(path.to_string());
    } else {
        return Err(ForgeError::new(format!(
            "the template lacks {}",
            full.display()
        )));
    }
    Ok(())
}

/// Removes exactly the lines `is_left_out` picks; their number must be `expected`.
fn without_lines(
    path: &str,
    text: &str,
    expected: usize,
    is_left_out: impl Fn(&str) -> bool,
) -> Result<String, ForgeError> {
    let lines: Vec<&str> = text.split_inclusive('\n').collect();
    let kept: Vec<&str> = lines
        .iter()
        .copied()
        .filter(|line| !is_left_out(line.trim_end_matches(['\r', '\n'])))
        .collect();
    let removed = lines.len() - kept.len();
    if removed != expected {
        return Err(ForgeError::new(format!(
            "the template and its template.json disagree: {path} should have {expected} line(s) \
             to leave out, found {removed}"
        )));
    }
    Ok(kept.concat())
}

fn text_of<'a>(files: &'a ProjectFiles, path: &str) -> Result<&'a str, ForgeError> {
    files
        .get(path)
        .and_then(|bytes| std::str::from_utf8(bytes).ok())
        .ok_or_else(|| ForgeError::new(format!("the template lacks the text file {path}")))
}

/// Leaves out every module the selection does not have: its folder, its list lines, its
/// dependency line.
fn leave_out_modules(
    files: &mut ProjectFiles,
    template: &Template,
    selection: &Selection,
) -> Result<(), ForgeError> {
    let rule = &template.spec.leave_out_a_module;
    for module in &template.spec.optional_modules {
        if selection.has(&module.id) {
            continue;
        }
        let inside = format!("{}/", module.directory);
        let before = files.len();
        files.retain(|path, _| !path.starts_with(&inside));
        if files.len() == before {
            return Err(ForgeError::new(format!(
                "the template has no files in {}",
                module.directory
            )));
        }
        let listed: Vec<String> = rule
            .module_list_lines
            .iter()
            .map(|line| line.replace("{id}", &module.id))
            .collect();
        let list = text_of(files, &rule.module_list_file)?;
        let list = without_lines(&rule.module_list_file, list, listed.len(), |line| {
            listed.iter().any(|found| found == line)
        })?;
        files.insert(rule.module_list_file.clone(), list.into_bytes());
        let start = rule
            .dependency_line_start
            .replace("{crate}", &module.package);
        let manifest = text_of(files, &rule.dependency_file)?;
        let manifest = without_lines(&rule.dependency_file, manifest, 1, |line| {
            line.starts_with(&start)
        })?;
        files.insert(rule.dependency_file.clone(), manifest.into_bytes());
    }
    Ok(())
}

/// The ids on the first line of `script` that starts with `header` (`nothing` means none).
fn listed<'a>(script: &'a str, header: &str) -> Option<Vec<&'a str>> {
    let line = script.lines().find_map(|line| line.strip_prefix(header))?;
    Some(
        line.split_whitespace()
            .filter(|id| *id != "nothing")
            .collect(),
    )
}

/// Keeps the verify scripts this selection can run. A folder of scripts left without any loses
/// its other files too (a runner without its scripts).
fn keep_scripts(
    files: &mut ProjectFiles,
    template: &Template,
    selection: &Selection,
) -> Result<(), ForgeError> {
    let rule = &template.spec.scripts;
    let inside = format!("{}/", rule.directory);
    let folder_of = |path: &str| {
        path.rsplit_once('/')
            .map_or("", |(folder, _)| folder)
            .to_string()
    };
    let mut dropped = Vec::new();
    for (path, bytes) in files.iter() {
        if !path.starts_with(&inside) || !path.ends_with(".cmds") {
            continue;
        }
        let script = String::from_utf8_lossy(bytes);
        let needs = listed(&script, &rule.needs_header).ok_or_else(|| {
            ForgeError::new(format!(
                "the template's {path} does not say what it needs (`{}...`)",
                rule.needs_header
            ))
        })?;
        let without = listed(&script, &rule.without_header).unwrap_or_default();
        let runs =
            needs.iter().all(|id| selection.has(id)) && !without.iter().any(|id| selection.has(id));
        if !runs {
            dropped.push(path.clone());
        }
    }
    for path in &dropped {
        files.remove(path);
    }
    for path in dropped {
        let folder = folder_of(&path);
        let prefix = format!("{folder}/");
        let has_scripts = files
            .keys()
            .any(|found| found.starts_with(&prefix) && found.ends_with(".cmds"));
        if !has_scripts {
            files.retain(|found, _| folder_of(found) != folder);
        }
    }
    Ok(())
}

/// The template's own package name and window title, which become the project's.
fn template_names(files: &ProjectFiles) -> Result<(String, String), ForgeError> {
    let quoted = |path: &str, start: &str| -> Result<String, ForgeError> {
        text_of(files, path)?
            .lines()
            .find_map(|line| line.strip_prefix(start))
            .and_then(|rest| rest.split('"').next())
            .map(str::to_string)
            .ok_or_else(|| {
                ForgeError::new(format!("the template's {path} has no line `{start}...\"`"))
            })
    };
    Ok((
        quoted("Cargo.toml", "name = \"")?,
        quoted("src/main.rs", "const WINDOW_TITLE: &str = \"")?,
    ))
}

/// The commit a lock file pins for the git repository whose address ends in `repository`.
fn pinned_commit(lock: &str, repository: &str) -> Option<String> {
    lock.lines()
        .filter(|line| line.starts_with("source = \"git+"))
        .find(|line| {
            line.contains(&format!("/{repository}#")) || line.contains(&format!("/{repository}?"))
        })
        .and_then(|line| line.rsplit_once('#'))
        .map(|(_, commit)| commit.trim_end_matches('"').to_string())
}

/// The template's own commit, when it is a git checkout and git is installed.
fn template_commit(folder: &Path) -> Option<String> {
    let output = Command::new("git")
        .arg("-C")
        .arg(folder)
        .args(["rev-parse", "HEAD"])
        .output()
        .ok()
        .filter(|output| output.status.success())?;
    Some(String::from_utf8_lossy(&output.stdout).trim().to_string())
}

/// What a project's own record says about it. Only what is shown to people.
#[derive(Debug, Clone, Default, Deserialize)]
pub struct ProjectInfo {
    /// The package name the game was created with.
    #[serde(default)]
    pub name: Option<String>,
    /// The choice taken of each option when the game was created.
    #[serde(default)]
    pub options: BTreeMap<String, String>,
}

/// Reads the record of the project in `folder`; refuses a folder that holds none.
pub fn read_project(folder: &Path) -> Result<ProjectInfo, ForgeError> {
    check_project(folder)?;
    let path = folder.join(PROJECT_FILE);
    let damaged = |error: String| {
        ForgeError::new(format!(
            "cannot read {} ({error}); restore the file the game was created with",
            path.display()
        ))
    };
    let text = fs::read_to_string(&path).map_err(|error| damaged(error.to_string()))?;
    serde_json::from_str(&text).map_err(|error| damaged(error.to_string()))
}

#[derive(Serialize)]
struct ProjectRecord<'a> {
    format: u32,
    name: &'a str,
    template: &'a str,
    template_commit: Option<String>,
    engine_commit: Option<String>,
    modules_commit: Option<String>,
    options: BTreeMap<&'a str, &'a str>,
    modules: &'a [String],
}

/// Every file of the project, without writing any.
pub fn project_files(
    template: &Template,
    selection: &Selection,
    name: &ProjectName,
    catalog: &Catalog,
) -> Result<ProjectFiles, ForgeError> {
    let mut paths = Vec::new();
    for entry in COPIED {
        collect(&template.folder, entry, &mut paths)?;
    }
    let mut files = ProjectFiles::new();
    for path in paths {
        let bytes = fs::read(template.folder.join(&path)).map_err(|error| {
            ForgeError::new(format!("cannot read the template's {path}: {error}"))
        })?;
        files.insert(path, bytes);
    }
    let modules = game_modules(&template.spec, selection, text_of(&files, "Cargo.toml")?);
    leave_out_modules(&mut files, template, selection)?;
    keep_scripts(&mut files, template, selection)?;

    let (package, title) = template_names(&files)?;
    let left_out: Vec<&str> = template
        .spec
        .optional_modules
        .iter()
        .filter(|module| !selection.has(&module.id))
        .map(|module| module.package.as_str())
        .collect();
    let lock = text_of(&files, "Cargo.lock")?.to_string();
    let lock = rewrite_lock(&lock, &left_out, &package, &name.package)?;
    for (path, bytes) in &mut files {
        if path == "Cargo.lock" {
            continue;
        }
        // Binary files (models, sounds) are not text and stay as they are.
        if let Ok(text) = std::str::from_utf8(bytes)
            && (text.contains(&package) || text.contains(&title))
        {
            *bytes = text
                .replace(&package, &name.package)
                .replace(&title, &name.title)
                .into_bytes();
        }
    }
    let record = ProjectRecord {
        format: 1,
        name: &name.package,
        template: &template.spec.template,
        template_commit: template_commit(&template.folder),
        engine_commit: pinned_commit(&lock, "Retreat-Engine-3D"),
        modules_commit: pinned_commit(&lock, "Retreat-Modules"),
        options: selection
            .choices
            .iter()
            .map(|(option, choice)| (option.as_str(), choice.as_str()))
            .collect(),
        modules: &modules,
    };
    let record = serde_json::to_string_pretty(&record)
        .map_err(|error| ForgeError::new(format!("cannot write {PROJECT_FILE}: {error}")))?;
    files.insert(PROJECT_FILE.to_string(), (record + "\n").into_bytes());
    let readme = documents::readme(name, selection, &modules, catalog, &files);
    let guide = documents::agent_guide(name, template, selection, &files);
    files.insert("README.md".to_string(), readme.into_bytes());
    files.insert("CLAUDE.md".to_string(), guide.into_bytes());
    files.insert("Cargo.lock".to_string(), lock.into_bytes());
    Ok(files)
}

/// Writes all files into `folder` (new or empty). They are first written beside it, so a failure
/// part way leaves no half project.
pub fn write_project(folder: &Path, files: &ProjectFiles) -> Result<(), ForgeError> {
    let folder: PathBuf = std::path::absolute(folder)
        .map_err(|error| ForgeError::new(format!("{}: {error}", folder.display())))?;
    let failed = |error: std::io::Error| {
        ForgeError::new(format!(
            "cannot write the project to {}: {error}",
            folder.display()
        ))
    };
    let mut staging_name = folder.file_name().unwrap_or_default().to_os_string();
    staging_name.push(".forge-partial");
    let staging = folder.with_file_name(staging_name);
    if staging.exists() {
        return Err(ForgeError::new(format!(
            "{} is left over from an interrupted create; delete it and try again",
            staging.display()
        )));
    }
    let written = (|| {
        for (path, bytes) in files {
            let target = staging.join(path);
            if let Some(parent) = target.parent() {
                fs::create_dir_all(parent)?;
            }
            fs::write(target, bytes)?;
        }
        if folder.is_dir() {
            // Only succeeds while it is still empty.
            fs::remove_dir(&folder)?;
        }
        fs::rename(&staging, &folder)
    })();
    if written.is_err() {
        // Only what this call itself wrote; the error that follows is what matters.
        let _ = fs::remove_dir_all(&staging);
    }
    written.map_err(failed)
}

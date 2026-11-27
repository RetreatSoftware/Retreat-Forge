//! The `assert.*` commands: what a script expects the screen to show.

use crate::command::Command;
use crate::view::View;
use retreat_forge::ForgeError;
use std::path::Path;

/// Checks `command` against the screen. Commands that are not assertions pass.
pub(crate) fn check(command: &Command, view: &View) -> Result<(), ForgeError> {
    let (holds, expected) = match command {
        Command::AssertChoice { option, choice } => (
            view.options.iter().any(|o| {
                o.id == *option && o.choices.iter().any(|c| c.id == *choice && c.selected)
            }),
            format!("`{option}` to be `{choice}`"),
        ),
        Command::AssertBusy(busy) => (view.busy == *busy, format!("busy {busy}")),
        Command::AssertCanCreate(can) => (view.can_create == *can, format!("can_create {can}")),
        Command::AssertCreated(folder) => (
            view.created
                .as_ref()
                .is_some_and(|made| Path::new(made) == folder),
            format!("the game in {} to be created", folder.display()),
        ),
        Command::AssertFile(path) => (path.is_file(), format!("the file {}", path.display())),
        Command::AssertGameName(title) => (
            view.game_name.as_deref() == Some(title),
            format!("the game to be called `{title}`"),
        ),
        Command::AssertProblem { field, text } => (
            problem(view, field)?
                .as_ref()
                .is_some_and(|shown| shown.contains(text)),
            format!("a problem at `{field}` saying `{text}`"),
        ),
        Command::AssertNoProblem(field) => (
            problem(view, field)?.is_none(),
            format!("no problem at `{field}`"),
        ),
        Command::AssertTask(status) => (
            view.task
                .as_ref()
                .is_some_and(|task| task.status == *status),
            format!("the build or game to be {status:?}"),
        ),
        Command::AssertTaskProblem(text) => (
            view.task
                .as_ref()
                .and_then(|task| task.problem.as_ref())
                .is_some_and(|problem| problem.contains(text)),
            format!("a failure saying `{text}`"),
        ),
        Command::AssertCanBuild(can) => (view.can_build == *can, format!("can_build {can}")),
        Command::AssertCanPlay(can) => (
            view.play
                .iter()
                .any(|play| play.id == "alone" && play.can_start == *can),
            format!("playing alone to be possible: {can}"),
        ),
        Command::AssertCanPackage(can) => (view.can_package == *can, format!("can_package {can}")),
        Command::AssertPackaged(folder) => (
            view.task
                .as_ref()
                .and_then(|task| task.package.as_ref())
                .is_some_and(|package| Path::new(&package.folder) == folder),
            format!("a package in {}", folder.display()),
        ),
        Command::AssertCanStop(can) => (view.stop.is_some() == *can, format!("can_stop {can}")),
        Command::AssertProject(title) => (
            view.project
                .as_ref()
                .is_some_and(|project| project.title == *title),
            format!("the current game to be `{title}`"),
        ),
        Command::AssertCreateHint(text) => (
            view.create_hint.is_some_and(|hint| hint.contains(text)),
            format!("Create to say `{text}`"),
        ),
        Command::AssertTaskHint(text) => (
            view.task
                .as_ref()
                .and_then(|task| task.hint)
                .is_some_and(|hint| hint.contains(text)),
            format!("the build or game to say `{text}`"),
        ),
        _ => return Ok(()),
    };
    if holds {
        return Ok(());
    }
    Err(ForgeError::new(format!(
        "expected {expected}; the screen shows: {}",
        serde_json::to_string(view).unwrap_or_default()
    )))
}

fn problem<'a>(view: &'a View, field: &str) -> Result<&'a Option<String>, ForgeError> {
    view.problems.field(field).ok_or_else(|| {
        ForgeError::new(format!(
            "there is no field `{field}`; use template, options, folder, name, create or open"
        ))
    })
}

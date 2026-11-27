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
                .is_some_and(|made| Path::new(&made.folder) == folder),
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
            "there is no field `{field}`; use template, options, folder, name or create"
        ))
    })
}

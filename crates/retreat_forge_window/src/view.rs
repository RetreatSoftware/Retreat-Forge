//! What the screen shows, worked out from the model. The UI draws exactly this and decides nothing:
//! which options exist, what is wrong where, and which buttons can be pressed.

use crate::model::{Model, Project};
use crate::output::Progress;
use crate::task::{PlayKind, Task, TaskStatus};
use retreat_forge::{ProjectName, Template, check_folder, select};
use serde::Serialize;
use std::path::Path;

#[derive(Debug, Clone, Serialize)]
pub struct ChoiceView {
    pub id: String,
    pub title: String,
    pub selected: bool,
}

#[derive(Debug, Clone, Serialize)]
pub struct OptionView {
    pub id: String,
    pub title: String,
    pub choices: Vec<ChoiceView>,
}

/// What is wrong, by the part of the screen that shows it.
#[derive(Debug, Clone, Default, Serialize)]
pub struct Problems {
    pub template: Option<String>,
    pub options: Option<String>,
    pub folder: Option<String>,
    pub name: Option<String>,
    /// Why the last creation failed.
    pub create: Option<String>,
    /// Why the last game could not be opened.
    pub open: Option<String>,
}

impl Problems {
    /// Those that keep Create from being pressed. A failed creation may be tried again.
    pub(crate) fn blocking(&self) -> Vec<String> {
        [&self.template, &self.options, &self.folder, &self.name]
            .into_iter()
            .flatten()
            .cloned()
            .collect()
    }

    /// The problem of a field named as in `assert.problem`; `None`: there is no such field.
    pub(crate) fn field(&self, field: &str) -> Option<&Option<String>> {
        match field {
            "template" => Some(&self.template),
            "options" => Some(&self.options),
            "folder" => Some(&self.folder),
            "name" => Some(&self.name),
            "create" => Some(&self.create),
            "open" => Some(&self.open),
            _ => None,
        }
    }
}

/// The current game.
#[derive(Debug, Clone, Serialize)]
pub struct ProjectView {
    pub folder: String,
    pub title: String,
    /// The titles of the choices it was created with, as far as the template still knows them.
    pub choices: Vec<String>,
}

/// A way to play, shown as a button.
#[derive(Debug, Clone, Serialize)]
pub struct PlayView {
    pub id: &'static str,
    pub title: &'static str,
    pub description: &'static str,
    pub can_start: bool,
}

/// A finished package for players.
#[derive(Debug, Clone, Serialize)]
pub struct PackageView {
    pub folder: String,
    /// What players download, as the packaging script says it.
    pub sizes: Option<String>,
}

/// The running or last build or game.
#[derive(Debug, Clone, Serialize)]
pub struct TaskView {
    pub status: TaskStatus,
    pub message: &'static str,
    /// What to do or expect next.
    pub hint: Option<&'static str>,
    /// Set while compiling.
    pub progress: Option<Progress>,
    /// Where browsers find the running server.
    pub addresses: Vec<String>,
    pub problem: Option<String>,
    /// Set once a package is finished.
    pub package: Option<PackageView>,
    pub log: Vec<String>,
}

#[derive(Debug, Clone, Serialize)]
pub struct View {
    pub options: Vec<OptionView>,
    pub folder: String,
    pub name: String,
    /// The title the game would get, when the name or folder gives a usable one.
    pub game_name: Option<String>,
    pub problems: Problems,
    pub can_create: bool,
    /// Why Create cannot be pressed, when no field says so itself.
    pub create_hint: Option<&'static str>,
    /// Something is running.
    pub busy: bool,
    /// A game is being created: its options, folder and name cannot be changed.
    pub creating: bool,
    /// The folder of the game just created.
    pub created: Option<String>,
    pub can_open: bool,
    /// The game that Build and Play act on.
    pub project: Option<ProjectView>,
    pub can_build: bool,
    pub play: Vec<PlayView>,
    pub can_package: bool,
    /// Beside the Package button: what it makes, or why it cannot here.
    pub package_note: &'static str,
    /// What the stop button says, when there is something to stop.
    pub stop: Option<&'static str>,
    pub task: Option<TaskView>,
}

fn is_taken(choices: &[(String, String)], option: &str, choice: &str) -> bool {
    choices.iter().any(|(o, c)| o == option && c == choice)
}

fn options(template: &Template, choices: &[(String, String)]) -> Vec<OptionView> {
    template
        .spec
        .options
        .iter()
        .map(|option| OptionView {
            id: option.id.clone(),
            title: option.title.clone(),
            choices: option
                .choices
                .iter()
                .map(|choice| ChoiceView {
                    id: choice.id.clone(),
                    title: choice.title.clone(),
                    selected: is_taken(choices, &option.id, &choice.id),
                })
                .collect(),
        })
        .collect()
}

/// The titles of the choices in `taken`, in the template's order.
fn choice_titles(template: &Template, taken: &[(String, String)]) -> Vec<String> {
    options(template, taken)
        .into_iter()
        .flat_map(|option| option.choices)
        .filter(|choice| choice.selected)
        .map(|choice| choice.title)
        .collect()
}

fn project_view(template: Option<&Template>, project: &Project) -> ProjectView {
    let taken: Vec<(String, String)> = project.info.options.clone().into_iter().collect();
    // The name it was created with; else what its folder would give; else the folder itself.
    let title = ProjectName::for_project(project.info.name.as_deref(), &project.folder)
        .map_or_else(
            |_| {
                let name = project.folder.file_name().unwrap_or_default();
                name.to_string_lossy().into_owned()
            },
            |name| name.title,
        );
    ProjectView {
        folder: project.folder.display().to_string(),
        title,
        choices: template.map_or_else(Vec::new, |template| choice_titles(template, &taken)),
    }
}

/// Why Create cannot be pressed although nothing is marked as wrong.
fn create_hint(model: &Model, has_folder: bool, taken: bool) -> Option<&'static str> {
    if model.creating {
        None
    } else if model.busy() {
        Some("To create another game, wait until the build or game ends, or stop it.")
    } else if taken {
        Some("To create another game, choose another folder.")
    } else if !has_folder {
        Some("First choose a folder for the game.")
    } else {
        None
    }
}

fn task_view(task: &Task) -> TaskView {
    TaskView {
        status: task.status,
        message: task.message(),
        hint: task.hint(),
        progress: task.progress.clone(),
        addresses: task.addresses.clone(),
        problem: task.problem.clone(),
        package: task
            .packaged
            .as_ref()
            .filter(|_| task.status == TaskStatus::Succeeded)
            .map(|packaged| PackageView {
                folder: packaged.folder.clone(),
                sizes: packaged.sizes.clone(),
            }),
        log: task.log.iter().cloned().collect(),
    }
}

/// What the Package button says beside it. The package's server is a Windows program for now.
fn package_note(windows: bool) -> &'static str {
    if windows {
        "One folder to copy to the Windows PC that hosts the game: a smaller browser game and its \
         server. Release builds; the first time takes about 30 minutes."
    } else {
        "Windows only for now."
    }
}

/// The two ways of playing with a server are the project's Windows scripts.
fn play_views(can_run: bool, windows: bool) -> Vec<PlayView> {
    PlayKind::ALL
        .into_iter()
        .map(|kind| {
            let here = windows || kind == PlayKind::Alone;
            PlayView {
                id: kind.id(),
                title: kind.title(),
                description: if here {
                    kind.description()
                } else {
                    "Windows only for now."
                },
                can_start: can_run && here,
            }
        })
        .collect()
}

pub(crate) fn view(model: &Model) -> View {
    let busy = model.busy();
    let mut problems = Problems {
        create: model.create_problem.clone(),
        open: model.open_problem.clone(),
        ..Default::default()
    };
    let template = model.template.as_ref().ok();
    if let Err(error) = &model.template {
        problems.template = Some(error.0.clone());
    }
    if let Some(template) = template {
        problems.options = select(&template.spec, &model.choices)
            .err()
            .map(|error| error.0);
    }
    let created = model.created.as_ref().map(|made| made.folder.clone());

    let folder = Path::new(model.folder.trim());
    let has_folder = !model.folder.trim().is_empty();
    // The typed folder may be the one of the current game, created or opened: it is full, and that
    // is no problem.
    let taken = has_folder
        && model
            .project
            .as_ref()
            .is_some_and(|project| project.folder == folder);
    // While a job runs the folder is being written, so it is not looked at.
    if has_folder && !taken {
        if !folder.is_absolute() {
            problems.folder =
                Some("write the folder's full path, starting at the drive or the root".to_string());
        } else if let (Some(template), false) = (template, model.creating) {
            problems.folder = check_folder(folder, &template.folder)
                .err()
                .map(|error| error.0);
        }
    }
    let asked = (!model.name.trim().is_empty()).then_some(model.name.as_str());
    let mut game_name = None;
    if asked.is_some() || has_folder {
        match ProjectName::for_project(asked, folder) {
            // Said only of a game still to be created.
            Ok(name) => game_name = (!taken).then_some(name.title),
            Err(error) => problems.name = Some(error.0),
        }
    }
    let hint = create_hint(model, has_folder, taken);
    let problems_are_clear = problems.blocking().is_empty();
    let can_create =
        template.is_some() && !busy && hint.is_none() && problems.blocking().is_empty();
    View {
        options: template.map_or_else(Vec::new, |template| options(template, &model.choices)),
        folder: model.folder.clone(),
        name: model.name.clone(),
        game_name,
        problems,
        can_create,
        create_hint: hint.filter(|_| problems_are_clear),
        busy,
        creating: model.creating,
        created,
        can_open: !busy,
        project: model
            .project
            .as_ref()
            .map(|project| project_view(template, project)),
        can_build: model.project.is_some() && !busy,
        play: play_views(model.project.is_some() && !busy, cfg!(windows)),
        can_package: model.project.is_some() && !busy && cfg!(windows),
        package_note: package_note(cfg!(windows)),
        stop: model
            .task
            .as_ref()
            .filter(|task| task.status == TaskStatus::Running)
            .map(|task| if task.kind.builds() { "Cancel" } else { "Stop" }),
        task: model.task.as_ref().map(task_view),
    }
}

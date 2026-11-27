//! What the screen shows, worked out from the model. The UI draws exactly this and decides nothing:
//! which options exist, what is wrong where, and which buttons can be pressed.

use crate::model::{Created, Model};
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
            _ => None,
        }
    }
}

#[derive(Debug, Clone, Serialize)]
pub struct CreatedView {
    pub folder: String,
    /// The titles of the choices the game was made with.
    pub choices: Vec<String>,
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
    /// A job is running; the fields cannot be changed.
    pub busy: bool,
    pub created: Option<CreatedView>,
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

fn created(template: &Template, made: &Created) -> CreatedView {
    CreatedView {
        folder: made.folder.clone(),
        choices: options(template, &made.choices)
            .into_iter()
            .flat_map(|option| option.choices)
            .filter(|choice| choice.selected)
            .map(|choice| choice.title)
            .collect(),
    }
}

pub(crate) fn view(model: &Model) -> View {
    let mut problems = Problems {
        create: model.create_problem.clone(),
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
    let created = template
        .zip(model.created.as_ref())
        .map(|(template, made)| created(template, made));

    let folder = Path::new(model.folder.trim());
    let has_folder = !model.folder.trim().is_empty();
    // The folder of the game just created is full, and that is no problem. While a job runs the
    // folder is being written, so it is not looked at.
    if has_folder && created.is_none() {
        if !folder.is_absolute() {
            problems.folder =
                Some("write the folder's full path, starting at the drive or the root".to_string());
        } else if let (Some(template), false) = (template, model.busy) {
            problems.folder = check_folder(folder, &template.folder)
                .err()
                .map(|error| error.0);
        }
    }
    let asked = (!model.name.trim().is_empty()).then_some(model.name.as_str());
    let mut game_name = None;
    if asked.is_some() || has_folder {
        match ProjectName::for_project(asked, folder) {
            Ok(name) => game_name = Some(name.title),
            Err(error) => problems.name = Some(error.0),
        }
    }
    let can_create = template.is_some()
        && has_folder
        && !model.busy
        && created.is_none()
        && problems.blocking().is_empty();
    View {
        options: template.map_or_else(Vec::new, |template| options(template, &model.choices)),
        folder: model.folder.clone(),
        name: model.name.clone(),
        game_name,
        problems,
        can_create,
        busy: model.busy,
        created,
    }
}

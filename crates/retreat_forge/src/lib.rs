//! The builder: a template folder and a choice per option become a standalone game project.
//!
//! The template (today only Retreat-Arena) is the single source of game code. This crate copies it,
//! leaves out the modules not chosen exactly as the template's `template.json` says, gives the copy
//! its own name and writes the project's own documents. Everything is prepared in memory and checked
//! before the first file is written, so a refused request leaves the disk untouched.
//!
//! Steps: [`Template::load`] -> [`select`] -> [`load_catalog`] and [`check_modules`] ->
//! [`project_files`] -> [`write_project`]. [`create`] runs them in that order. A created project is
//! started as [`play_invocation`] says and packaged for players as [`package_invocation`] says.

mod catalog;
mod documents;
mod error;
mod lockfile;
mod name;
mod play;
mod project;
mod selection;
mod template;

use std::path::Path;

pub use catalog::{Catalog, check_modules, load_catalog};
pub use error::ForgeError;
pub use lockfile::rewrite_lock;
pub use name::ProjectName;
pub use play::{
    Invocation, PACKAGE_SCRIPT, PlayMode, build_invocations, check_project, package_invocation,
    play_invocation,
};
pub use project::{
    PROJECT_FILE, ProjectFiles, ProjectInfo, check_folder, project_files, read_project,
    write_project,
};
pub use selection::{Selection, select};
pub use template::{Template, TemplateSpec, default_template_folder};

/// What the user asked `create` for.
pub struct CreateRequest<'a> {
    pub template: &'a Path,
    /// Where the project goes: a folder that does not exist yet, or an empty one.
    pub folder: &'a Path,
    /// `None` takes the folder's name.
    pub name: Option<&'a str>,
    /// `(option, choice)`; an option left out takes the template's default.
    pub choices: &'a [(String, String)],
}

/// Creates the project and returns what was chosen. On an error nothing was written.
pub fn create(request: &CreateRequest) -> Result<Selection, ForgeError> {
    let template = Template::load(request.template)?;
    let selection = select(&template.spec, request.choices)?;
    let name = ProjectName::for_project(request.name, request.folder)?;
    check_folder(request.folder, request.template)?;
    let catalog = load_catalog(&template)?;
    check_modules(&template, &selection, &catalog)?;
    let files = project_files(&template, &selection, &name, &catalog)?;
    write_project(request.folder, &files)?;
    Ok(selection)
}

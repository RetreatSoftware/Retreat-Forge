//! A template folder and its `template.json`.

use crate::error::ForgeError;
use serde::Deserialize;
use std::fs;
use std::path::{Path, PathBuf};

const SPEC_FILE: &str = "template.json";

/// `template.json`, as the template writes it.
#[derive(Debug, Clone, Deserialize)]
pub struct TemplateSpec {
    /// The template's id (`arena`).
    pub template: String,
    pub options: Vec<OptionSpec>,
    pub optional_modules: Vec<ModuleSpec>,
    pub leave_out_a_module: LeaveOutRule,
    pub scripts: ScriptRule,
}

#[derive(Debug, Clone, Deserialize)]
pub struct OptionSpec {
    pub id: String,
    pub title: String,
    /// The choice taken when the user names none.
    pub default: String,
    pub choices: Vec<ChoiceSpec>,
}

#[derive(Debug, Clone, Deserialize)]
pub struct ChoiceSpec {
    pub id: String,
    pub title: String,
    /// The optional modules this choice includes.
    pub modules: Vec<String>,
}

#[derive(Debug, Clone, Deserialize)]
pub struct ModuleSpec {
    pub id: String,
    /// Its package name.
    #[serde(rename = "crate")]
    pub package: String,
    /// Holds all of its code in the game.
    pub directory: String,
    /// Optional modules it cannot be in a game without.
    pub requires: Vec<String>,
}

/// What to remove besides the module's directory. `{id}` and `{crate}` stand for the module's.
#[derive(Debug, Clone, Deserialize)]
pub struct LeaveOutRule {
    pub module_list_file: String,
    pub module_list_lines: Vec<String>,
    pub dependency_file: String,
    pub dependency_line_start: String,
}

/// How a verify script says which modules it needs.
#[derive(Debug, Clone, Deserialize)]
pub struct ScriptRule {
    pub directory: String,
    pub needs_header: String,
    pub without_header: String,
}

/// Where the template is when nobody names one: the `RETREAT_TEMPLATE` environment variable, else
/// the Retreat-Arena folder next to Retreat-Forge.
pub fn default_template_folder() -> PathBuf {
    std::env::var_os("RETREAT_TEMPLATE")
        .map(PathBuf::from)
        .unwrap_or_else(|| Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../Retreat-Arena"))
}

/// A template on disk.
#[derive(Debug, Clone)]
pub struct Template {
    pub folder: PathBuf,
    pub spec: TemplateSpec,
}

impl Template {
    pub fn load(folder: &Path) -> Result<Self, ForgeError> {
        let path = folder.join(SPEC_FILE);
        let text = fs::read_to_string(&path).map_err(|error| {
            ForgeError::new(format!(
                "there is no game template at {}: cannot read {SPEC_FILE} ({error}). Clone \
                 Retreat-Arena next to Retreat-Forge, or name its folder in the RETREAT_TEMPLATE \
                 environment variable (command line: --template <folder>)",
                folder.display()
            ))
        })?;
        let spec: TemplateSpec = serde_json::from_str(&text).map_err(|error| {
            ForgeError::new(format!(
                "{} is not a template description this Forge can read: {error}",
                path.display()
            ))
        })?;
        Ok(Self {
            folder: folder.to_path_buf(),
            spec,
        })
    }
}

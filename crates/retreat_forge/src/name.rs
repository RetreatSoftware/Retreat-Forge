//! A project's name: its package (and executable) name and its title.

use crate::error::ForgeError;
use std::path::Path;

/// Names Cargo or the game's dependencies already use.
const TAKEN: &[&str] = &[
    "test",
    "core",
    "std",
    "alloc",
    "proc_macro",
    "bevy",
    "build",
];

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ProjectName {
    /// Lowercase letters, digits and `_`: `my_game`.
    pub package: String,
    /// For the window and the documents: `My Game`.
    pub title: String,
}

impl ProjectName {
    /// From `asked`, or else from the folder's name. Spaces and `-` become `_`.
    pub fn for_project(asked: Option<&str>, folder: &Path) -> Result<Self, ForgeError> {
        let text = match asked {
            Some(name) => name.to_string(),
            None => folder
                .file_name()
                .and_then(|name| name.to_str())
                .ok_or_else(|| {
                    ForgeError::new(
                        "the folder has no name to call the game by; give the game a name",
                    )
                })?
                .to_string(),
        };
        let package = text.trim().to_lowercase().replace([' ', '-'], "_");
        let starts_with_letter = package.starts_with(|c: char| c.is_ascii_lowercase());
        let plain = package
            .chars()
            .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '_');
        if !starts_with_letter || !plain || package.len() > 50 {
            return Err(ForgeError::new(format!(
                "`{text}` cannot name a game: start with a letter and use only letters a-z, \
                 digits, spaces, `-` or `_` (at most 50); give the game another name"
            )));
        }
        if TAKEN.contains(&package.as_str()) || package.starts_with("retreat_") {
            return Err(ForgeError::new(format!(
                "`{package}` is a name the game's own building blocks use; give the game another \
                 name"
            )));
        }
        let title = package
            .split('_')
            .filter(|word| !word.is_empty())
            .map(|word| word[..1].to_uppercase() + &word[1..])
            .collect::<Vec<_>>()
            .join(" ");
        Ok(Self { package, title })
    }
}

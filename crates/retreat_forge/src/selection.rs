//! Which choice each option takes and which optional modules that means. Pure.

use crate::error::ForgeError;
use crate::template::TemplateSpec;

/// A complete, valid selection.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Selection {
    /// `(option, choice)` for every option, in the template's order.
    pub choices: Vec<(String, String)>,
    /// The optional modules in the game, in the order the template lists them.
    pub modules: Vec<String>,
}

impl Selection {
    pub fn has(&self, module: &str) -> bool {
        self.modules.iter().any(|found| found == module)
    }
}

/// The selection that `asked` (`(option, choice)` pairs) means. Every problem is listed.
pub fn select(spec: &TemplateSpec, asked: &[(String, String)]) -> Result<Selection, ForgeError> {
    let mut problems = Vec::new();
    for (index, (option, _)) in asked.iter().enumerate() {
        if !spec.options.iter().any(|found| found.id == *option) {
            let known: Vec<&str> = spec.options.iter().map(|found| found.id.as_str()).collect();
            problems.push(format!(
                "there is no option `{option}`; the options are: {}",
                known.join(", ")
            ));
        } else if asked[..index].iter().any(|(earlier, _)| earlier == option) {
            problems.push(format!("the option `{option}` is set twice; set it once"));
        }
    }
    let mut choices = Vec::new();
    let mut wanted: Vec<&str> = Vec::new();
    for option in &spec.options {
        let id = asked
            .iter()
            .find(|(name, _)| *name == option.id)
            .map_or(&option.default, |(_, choice)| choice);
        let Some(choice) = option.choices.iter().find(|found| found.id == *id) else {
            let known: Vec<&str> = option
                .choices
                .iter()
                .map(|found| found.id.as_str())
                .collect();
            problems.push(format!(
                "`{id}` is not a choice of `{}`; choose one of: {}",
                option.id,
                known.join(", ")
            ));
            continue;
        };
        choices.push((option.id.clone(), choice.id.clone()));
        wanted.extend(choice.modules.iter().map(String::as_str));
    }
    for id in &wanted {
        let Some(module) = spec.optional_modules.iter().find(|found| found.id == *id) else {
            problems.push(format!(
                "the template offers the module `{id}` but does not describe it in optional_modules"
            ));
            continue;
        };
        for needed in &module.requires {
            if !wanted.contains(&needed.as_str()) {
                problems.push(format!(
                    "`{id}` needs `{needed}`, which this selection leaves out; choose an option \
                     that includes it, or leave out `{id}`"
                ));
            }
        }
    }
    if !problems.is_empty() {
        return Err(ForgeError::new(problems.join("\n")));
    }
    let modules = spec
        .optional_modules
        .iter()
        .filter(|module| wanted.contains(&module.id.as_str()))
        .map(|module| module.id.clone())
        .collect();
    Ok(Selection { choices, modules })
}

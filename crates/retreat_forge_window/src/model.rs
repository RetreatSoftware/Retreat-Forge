//! What the window knows, and what each command changes. Nothing here runs a job: a command that
//! starts one returns it, and the session runs it.

use crate::view::view;
use retreat_forge::{ForgeError, Template, default_template_folder, select};
use std::path::PathBuf;

/// A game that was created.
#[derive(Debug, Clone)]
pub(crate) struct Created {
    /// As the user wrote it.
    pub folder: String,
    pub choices: Vec<(String, String)>,
}

/// What `create` needs, copied out so that it runs without holding the state.
#[derive(Debug, Clone)]
pub(crate) struct CreateJob {
    pub template: PathBuf,
    pub folder: String,
    pub name: Option<String>,
    pub choices: Vec<(String, String)>,
}

#[derive(Debug)]
pub(crate) struct Model {
    pub template: Result<Template, ForgeError>,
    /// `(option, choice)` for every option of the template, in its order.
    pub choices: Vec<(String, String)>,
    pub folder: String,
    /// Empty: the game is named after its folder.
    pub name: String,
    pub busy: bool,
    pub create_problem: Option<String>,
    pub created: Option<Created>,
}

fn default_choices(template: &Result<Template, ForgeError>) -> Vec<(String, String)> {
    template.as_ref().map_or_else(
        |_| Vec::new(),
        |template| {
            let options = &template.spec.options;
            options
                .iter()
                .map(|option| (option.id.clone(), option.default.clone()))
                .collect()
        },
    )
}

impl Model {
    pub fn new(template_folder: Option<PathBuf>) -> Self {
        let template = Template::load(&template_folder.unwrap_or_else(default_template_folder));
        Self {
            choices: default_choices(&template),
            template,
            folder: String::new(),
            name: String::new(),
            busy: false,
            create_problem: None,
            created: None,
        }
    }

    /// Refuses a change while a job is running (it works on a copy of these values), and forgets
    /// why the last creation failed: it was about the values before the change.
    fn editable(&mut self) -> Result<(), ForgeError> {
        if self.busy {
            return Err(ForgeError::new("wait until the game is created"));
        }
        self.create_problem = None;
        Ok(())
    }

    /// Reads another template; its options start at their defaults. Folder and name stay.
    pub fn load_template(&mut self, folder: Option<PathBuf>) -> Result<(), ForgeError> {
        self.editable()?;
        let fresh = Self::new(folder);
        self.template = fresh.template;
        self.choices = fresh.choices;
        Ok(())
    }

    pub fn set_option(&mut self, option: &str, choice: &str) -> Result<(), ForgeError> {
        self.editable()?;
        let template = self.template.as_ref().map_err(Clone::clone)?;
        // The builder's own words for an unknown option or choice.
        select(&template.spec, &[(option.to_string(), choice.to_string())])?;
        for (found, taken) in &mut self.choices {
            if found == option {
                *taken = choice.to_string();
            }
        }
        Ok(())
    }

    pub fn set_folder(&mut self, folder: &str) -> Result<(), ForgeError> {
        self.editable()?;
        if self.folder != folder {
            self.folder = folder.to_string();
            self.created = None;
        }
        Ok(())
    }

    pub fn set_name(&mut self, name: &str) -> Result<(), ForgeError> {
        self.editable()?;
        self.name = name.to_string();
        Ok(())
    }

    /// Marks the window busy and returns the job to run.
    pub fn start_create(&mut self) -> Result<CreateJob, ForgeError> {
        self.editable()?;
        let shown = view(self);
        if !shown.can_create {
            let problems = shown.problems.blocking();
            return Err(ForgeError::new(if problems.is_empty() {
                "the game cannot be created yet: choose a new or empty folder".to_string()
            } else {
                problems.join("\n")
            }));
        }
        let template = self.template.as_ref().map_err(Clone::clone)?;
        let job = CreateJob {
            template: template.folder.clone(),
            folder: self.folder.clone(),
            name: (!self.name.trim().is_empty()).then(|| self.name.clone()),
            choices: self.choices.clone(),
        };
        self.busy = true;
        self.created = None;
        Ok(job)
    }

    pub fn finish_create(&mut self, job: CreateJob, result: Result<(), ForgeError>) {
        self.busy = false;
        match result {
            Ok(()) => {
                self.created = Some(Created {
                    folder: job.folder,
                    choices: job.choices,
                });
            }
            Err(error) => self.create_problem = Some(error.0),
        }
    }
}

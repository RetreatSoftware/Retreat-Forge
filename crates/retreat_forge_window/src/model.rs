//! What the window knows, and what each command changes. Nothing here runs a job: a command that
//! starts one returns it, and the session runs it.

use crate::process::Ending;
use crate::task::{Task, TaskJob, TaskKind, TaskStatus};
use crate::view::view;
use retreat_forge::{ForgeError, Template, check_project, default_template_folder, select};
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
    /// A game is being created.
    pub creating: bool,
    pub create_problem: Option<String>,
    pub created: Option<Created>,
    /// The game that Build and Play act on: the last one created or opened.
    pub project: Option<PathBuf>,
    /// The running or last build or game of the project.
    pub task: Option<Task>,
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
            creating: false,
            create_problem: None,
            created: None,
            project: None,
            task: None,
        }
    }

    /// A job is running.
    pub fn busy(&self) -> bool {
        self.creating
            || self
                .task
                .as_ref()
                .is_some_and(|task| task.status == TaskStatus::Running)
    }

    fn idle(&self) -> Result<(), ForgeError> {
        if self.creating {
            Err(ForgeError::new("wait until the game is created"))
        } else if self.busy() {
            Err(ForgeError::new(
                "something is still running: wait for it to end, or stop it",
            ))
        } else {
            Ok(())
        }
    }

    /// Refuses a change while a job is running (it works on a copy of these values), and forgets
    /// why the last creation failed: it was about the values before the change.
    fn editable(&mut self) -> Result<(), ForgeError> {
        self.idle()?;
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
        self.creating = true;
        self.created = None;
        Ok(job)
    }

    pub fn finish_create(&mut self, job: CreateJob, result: Result<(), ForgeError>) {
        self.creating = false;
        match result {
            Ok(()) => {
                self.project = Some(PathBuf::from(job.folder.trim()));
                self.task = None;
                self.created = Some(Created {
                    folder: job.folder,
                    choices: job.choices,
                });
            }
            Err(error) => self.create_problem = Some(error.0),
        }
    }

    pub fn open_project(&mut self, folder: &str) -> Result<(), ForgeError> {
        self.idle()?;
        let folder = PathBuf::from(folder);
        if !folder.is_absolute() {
            return Err(ForgeError::new("write the game's full folder path"));
        }
        check_project(&folder)?;
        self.project = Some(folder);
        self.task = None;
        Ok(())
    }

    /// Marks a build or game as running and returns the job to run.
    pub fn start_task(&mut self, kind: TaskKind) -> Result<TaskJob, ForgeError> {
        self.idle()?;
        let folder = self
            .project
            .clone()
            .ok_or_else(|| ForgeError::new("there is no game yet: create one first"))?;
        match TaskJob::new(kind, folder) {
            Ok(job) => {
                self.task = Some(Task::started(kind));
                Ok(job)
            }
            Err(error) => {
                // Shown where a failed build or game shows its reason.
                let mut task = Task::started(kind);
                task.finish("", Err(error.clone()));
                self.task = Some(task);
                Err(error)
            }
        }
    }

    pub fn finish_task(&mut self, command: &str, result: Result<Ending, ForgeError>) {
        if let Some(task) = &mut self.task {
            task.finish(command, result);
        }
    }
}

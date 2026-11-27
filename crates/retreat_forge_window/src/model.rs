//! What the window knows, and what each command changes. Nothing here runs a job: a command that
//! starts one returns it, and the session runs it.

use crate::process::Ending;
use crate::task::{Task, TaskJob, TaskKind, TaskStatus};
use crate::view::view;
use retreat_forge::{
    ForgeError, ProjectInfo, Template, default_template_folder, read_project, select,
};
use std::path::PathBuf;

/// A game that was created.
#[derive(Debug, Clone)]
pub(crate) struct Created {
    /// As the user wrote it.
    pub folder: String,
}

/// The game that Build and Play act on, with what its record says.
#[derive(Debug, Clone)]
pub(crate) struct Project {
    pub folder: PathBuf,
    pub info: ProjectInfo,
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
    /// The last game created or opened.
    pub project: Option<Project>,
    /// Why the last game could not be opened.
    pub open_problem: Option<String>,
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
            open_problem: None,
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

    pub fn idle(&self) -> Result<(), ForgeError> {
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

    /// Refuses a change to what is being created while it is (a build or a game does not use
    /// these values), and forgets why the last creation failed: it was about the values before.
    fn editable(&mut self) -> Result<(), ForgeError> {
        if self.creating {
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
        self.idle()?;
        self.editable()?;
        self.open_problem = None;
        let shown = view(self);
        if !shown.can_create {
            let problems = shown.problems.blocking();
            return Err(ForgeError::new(if problems.is_empty() {
                shown
                    .create_hint
                    .unwrap_or("the game cannot be created yet")
                    .to_string()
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
                let folder = PathBuf::from(job.folder.trim());
                // A record that cannot be read leaves the game usable; only its title is missed.
                let info = read_project(&folder).unwrap_or_default();
                self.project = Some(Project { folder, info });
                self.task = None;
                self.created = Some(Created { folder: job.folder });
            }
            Err(error) => self.create_problem = Some(error.0),
        }
    }

    /// Takes the game in `folder` as the current one. A folder that holds no game is a problem
    /// shown on the screen, not a refused command: the person chose it in a dialog.
    pub fn open_project(&mut self, folder: &str) -> Result<(), ForgeError> {
        self.idle()?;
        let folder = PathBuf::from(folder);
        let opened = if folder.is_absolute() {
            read_project(&folder)
        } else {
            Err(ForgeError::new("write the game's full folder path"))
        };
        match opened {
            Ok(info) => {
                // The "created" message is about another game, or says what is now shown below.
                self.created = None;
                self.project = Some(Project { folder, info });
                self.open_problem = None;
                self.task = None;
            }
            Err(error) => self.open_problem = Some(error.0),
        }
        Ok(())
    }

    /// Marks a build or game as running and returns the job to run.
    pub fn start_task(&mut self, kind: TaskKind) -> Result<TaskJob, ForgeError> {
        self.idle()?;
        let folder = self
            .project
            .as_ref()
            .map(|project| project.folder.clone())
            .ok_or_else(|| ForgeError::new("there is no game yet: create or open one first"))?;
        self.open_problem = None;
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

//! One window's running state: takes command lines, runs jobs on their own thread so that the
//! window never freezes, and answers with the screen.

use crate::assertions;
use crate::command::{Command, parse_command};
use crate::model::{CreateJob, Model};
use crate::view::{View, view};
use retreat_forge::{CreateRequest, ForgeError, create};
use serde::Serialize;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::thread;
use std::time::Duration;

/// How long `wait.idle` waits. Creating reads the engine and modules, which downloads them once.
const WAIT_LIMIT: Duration = Duration::from_secs(600);

/// The answer to a command.
#[derive(Debug, Clone, Serialize)]
pub struct Response {
    pub view: View,
    /// Why the command was refused or an assertion failed.
    pub error: Option<String>,
    /// The host should ask for a folder and send it as `project.folder`.
    pub pick_folder: bool,
}

struct State {
    model: Model,
    /// A held job does not start (`job.hold`).
    held: bool,
}

struct Shared {
    state: Mutex<State>,
    changed: Condvar,
}

impl Shared {
    fn lock(&self) -> MutexGuard<'_, State> {
        // A panic while the lock was held leaves plain data behind; it stays usable.
        self.state
            .lock()
            .unwrap_or_else(|poison| poison.into_inner())
    }
}

#[derive(Clone)]
pub struct Session {
    shared: Arc<Shared>,
}

impl Session {
    /// `template`: the template folder; `None` takes the default one.
    pub fn new(template: Option<PathBuf>) -> Self {
        let state = State {
            model: Model::new(template),
            held: false,
        };
        Self {
            shared: Arc::new(Shared {
                state: Mutex::new(state),
                changed: Condvar::new(),
            }),
        }
    }

    /// Runs one command line. Only `wait.idle` waits for a job.
    pub fn dispatch(&self, line: &str) -> Response {
        let mut pick_folder = false;
        let result = parse_command(line).and_then(|command| {
            pick_folder = command == Command::ProjectBrowse;
            self.run(command)
        });
        let state = self.shared.lock();
        Response {
            view: view(&state.model),
            error: result.err().map(|error| error.0),
            pick_folder,
        }
    }

    fn run(&self, command: Command) -> Result<(), ForgeError> {
        if command == Command::WaitIdle {
            return self.wait_idle();
        }
        let mut state = self.shared.lock();
        match command {
            // The host acts on these.
            Command::ViewGet | Command::ProjectBrowse | Command::Snapshot(_) | Command::Quit => {}
            Command::TemplateLoad(folder) => state.model.load_template(folder)?,
            Command::OptionSet { option, choice } => state.model.set_option(&option, &choice)?,
            Command::ProjectFolder(folder) => state.model.set_folder(&folder)?,
            Command::ProjectName(name) => state.model.set_name(&name)?,
            Command::ProjectCreate => {
                let job = state.model.start_create()?;
                self.spawn(job);
            }
            Command::JobHold => state.held = true,
            Command::JobRelease => {
                state.held = false;
                self.shared.changed.notify_all();
            }
            assertion => assertions::check(&assertion, &view(&state.model))?,
        }
        Ok(())
    }

    fn spawn(&self, job: CreateJob) {
        let shared = Arc::clone(&self.shared);
        thread::spawn(move || {
            drop(shared.changed.wait_while(shared.lock(), |state| state.held));
            // A panic must not leave the window busy for ever.
            let result = std::panic::catch_unwind(|| run_create(&job)).unwrap_or_else(|_| {
                Err(ForgeError::new(
                    "creating the game stopped unexpectedly; this is a fault in Forge",
                ))
            });
            shared.lock().model.finish_create(job, result);
            shared.changed.notify_all();
        });
    }

    fn wait_idle(&self) -> Result<(), ForgeError> {
        let state = self.shared.lock();
        if state.held && state.model.busy {
            return Err(ForgeError::new(
                "the job is held; send job.release before wait.idle",
            ));
        }
        let (_state, waited) = self
            .shared
            .changed
            .wait_timeout_while(state, WAIT_LIMIT, |state| state.model.busy)
            .unwrap_or_else(|poison| poison.into_inner());
        if waited.timed_out() {
            return Err(ForgeError::new(format!(
                "still busy after {} seconds",
                WAIT_LIMIT.as_secs()
            )));
        }
        Ok(())
    }
}

fn run_create(job: &CreateJob) -> Result<(), ForgeError> {
    create(&CreateRequest {
        template: &job.template,
        folder: Path::new(job.folder.trim()),
        name: job.name.as_deref(),
        choices: &job.choices,
    })
    .map(|_| ())
}

//! One window's running state: takes command lines, runs jobs on their own thread so that the
//! window never freezes, and answers with the screen.

use crate::assertions;
use crate::command::{Command, parse_command};
use crate::lan_tools;
use crate::model::{CreateJob, Model};
use crate::process::{Ending, run_tree};
use crate::task::{PlayKind, TaskJob, TaskKind};
use crate::view::{View, view};
use retreat_forge::{CreateRequest, ForgeError, create};
use serde::Serialize;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::thread;
use std::time::{Duration, Instant};

/// How long a `wait.*` command waits: a game's first build takes many minutes.
const WAIT_LIMIT: Duration = Duration::from_secs(1800);
/// How often a waiting command looks again at what announces no change (a file).
const WAIT_LOOK_EVERY: Duration = Duration::from_millis(100);
/// How long `assert.still` watches a file.
const STILL_FOR: Duration = Duration::from_millis(1500);
/// How long closing the window waits for what it stops. The system ends it anyway.
const SHUTDOWN_LIMIT: Duration = Duration::from_secs(10);

/// The answer to a command.
#[derive(Debug, Clone, Serialize)]
pub struct Response {
    pub view: View,
    /// Why the command was refused or an assertion failed.
    pub error: Option<String>,
    /// The host should ask for a folder and send it as the argument of this command.
    pub pick_folder: Option<&'static str>,
}

struct State {
    model: Model,
    /// A held job does not start (`job.hold`).
    held: bool,
    /// Set to end the running build or game.
    stop: Arc<AtomicBool>,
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
            stop: Arc::new(AtomicBool::new(false)),
        };
        Self {
            shared: Arc::new(Shared {
                state: Mutex::new(state),
                changed: Condvar::new(),
            }),
        }
    }

    /// Ends whatever is running and waits until it is gone: for closing the window.
    pub fn shutdown(&self) {
        let state = self.shared.lock();
        state.stop.store(true, Ordering::SeqCst);
        // A job being created cannot be stopped; it is short.
        drop(
            self.shared
                .changed
                .wait_timeout_while(state, SHUTDOWN_LIMIT, |state| state.model.busy()),
        );
    }

    /// Runs one command line. Only the `wait.*` commands and `assert.still` take time.
    pub fn dispatch(&self, line: &str) -> Response {
        let mut pick_folder = None;
        let result = parse_command(line).and_then(|command| {
            pick_folder = match command {
                Command::ProjectBrowse => Some("project.folder"),
                Command::ProjectOpenBrowse => Some("project.open"),
                _ => None,
            };
            self.run(command)
        });
        // A refused request asks for nothing.
        if result.is_err() {
            pick_folder = None;
        }
        let state = self.shared.lock();
        Response {
            view: view(&state.model),
            error: result.err().map(|error| error.0),
            pick_folder,
        }
    }

    fn run(&self, command: Command) -> Result<(), ForgeError> {
        match &command {
            Command::WaitIdle => return self.wait_idle(),
            Command::WaitLog(text) => {
                return self.wait_for(&format!("the log to show `{text}`"), |model| {
                    model
                        .task
                        .as_ref()
                        .is_some_and(|task| task.log.iter().any(|line| line.contains(text)))
                });
            }
            Command::WaitProgress => {
                return self.wait_for("the build to say how far it is", |model| {
                    model
                        .task
                        .as_ref()
                        .is_some_and(|task| task.progress.is_some())
                });
            }
            Command::WaitFile(path) => {
                return self.wait_for(&format!("the file {}", path.display()), |_| path.is_file());
            }
            Command::AssertStill(path) => return still(path),
            _ => {}
        }
        let mut state = self.shared.lock();
        match command {
            // The host acts on these.
            Command::ViewGet | Command::ProjectBrowse | Command::Snapshot(_) | Command::Quit => {}
            Command::ProjectOpenBrowse => state.model.idle()?,
            Command::TemplateLoad(folder) => state.model.load_template(folder)?,
            Command::OptionSet { option, choice } => state.model.set_option(&option, &choice)?,
            Command::ProjectFolder(folder) => state.model.set_folder(&folder)?,
            Command::ProjectName(name) => state.model.set_name(&name)?,
            Command::ProjectCreate => {
                let job = state.model.start_create()?;
                self.spawn_create(job);
            }
            Command::ProjectOpen(folder) => state.model.open_project(&folder)?,
            Command::GameBuild => {
                let job = state.model.start_task(TaskKind::Build)?;
                self.spawn_task(&mut state, job);
            }
            Command::GamePlay(kind) => {
                let job = state.model.start_task(TaskKind::Play(kind))?;
                self.spawn_task(&mut state, job);
            }
            Command::GamePackage => {
                let job = state.model.start_task(TaskKind::Package)?;
                self.spawn_task(&mut state, job);
            }
            Command::GameStop => {
                if !state.model.busy() || state.model.creating {
                    return Err(ForgeError::new("no build or game is running"));
                }
                state.stop.store(true, Ordering::SeqCst);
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

    fn spawn_task(&self, state: &mut State, job: TaskJob) {
        // Each task has its own flag, so that a late stop cannot reach the next one.
        state.stop = Arc::new(AtomicBool::new(false));
        let stop = Arc::clone(&state.stop);
        let shared = Arc::clone(&self.shared);
        thread::spawn(move || {
            let mut command = String::new();
            // A panic must not leave the window busy for ever.
            let result = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
                run_task(&shared, &job, &stop, &mut command)
            }))
            .unwrap_or_else(|_| {
                Err(ForgeError::new(
                    "running the game stopped unexpectedly; this is a fault in Forge",
                ))
            });
            shared.lock().model.finish_task(&command, result);
            shared.changed.notify_all();
        });
    }

    fn spawn_create(&self, job: CreateJob) {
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
        if state.held && state.model.creating {
            return Err(ForgeError::new(
                "the job is held; send job.release before wait.idle",
            ));
        }
        drop(state);
        self.wait_for("everything to end", |model| !model.busy())
    }

    /// Waits until `done`. Gives up when nothing is running any more that could bring it about.
    fn wait_for(&self, what: &str, done: impl Fn(&Model) -> bool) -> Result<(), ForgeError> {
        let deadline = Instant::now() + WAIT_LIMIT;
        let mut state = self.shared.lock();
        loop {
            let over = !state.model.busy();
            if done(&state.model) {
                return Ok(());
            }
            if over || Instant::now() > deadline {
                return Err(ForgeError::new(format!(
                    "waited for {what} {}; the screen shows: {}",
                    if over {
                        "but nothing is running"
                    } else {
                        "for too long"
                    },
                    serde_json::to_string(&view(&state.model)).unwrap_or_default()
                )));
            }
            state = self
                .shared
                .changed
                .wait_timeout(state, WAIT_LOOK_EVERY)
                .unwrap_or_else(|poison| poison.into_inner())
                .0;
        }
    }
}

/// The steps of a task one after the other; the first that does not end well ends the task.
/// `command` is left as the step that ran last.
fn run_task(
    shared: &Shared,
    job: &TaskJob,
    stop: &AtomicBool,
    command: &mut String,
) -> Result<Ending, ForgeError> {
    // Packaging needs no check here: the project's own script lists what it lacks first, and
    // `explain` passes that on.
    if job.kind == TaskKind::Play(PlayKind::Lan) {
        lan_tools::check(&job.folder)?;
    }
    let mut ending = Ending::Exited(Some(0));
    for step in &job.steps {
        *command = step.line();
        ending = run_tree(&job.folder, step, stop, |line| {
            if let Some(task) = &mut shared.lock().model.task {
                task.take(line);
            }
            shared.changed.notify_all();
        })?;
        if ending != Ending::Exited(Some(0)) {
            break;
        }
    }
    Ok(ending)
}

fn still(path: &Path) -> Result<(), ForgeError> {
    let size = || {
        std::fs::metadata(path)
            .map(|found| found.len())
            .map_err(|error| ForgeError::new(format!("cannot look at {}: {error}", path.display())))
    };
    let before = size()?;
    thread::sleep(STILL_FOR);
    let after = size()?;
    if before == after {
        Ok(())
    } else {
        Err(ForgeError::new(format!(
            "{} is still being written ({before} then {after} bytes): its program is running",
            path.display()
        )))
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

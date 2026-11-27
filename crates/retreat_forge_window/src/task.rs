//! A build or a game of the current project: what it runs and how it is going.

use crate::explain::explain;
use crate::output::{
    Progress, cargo_progress, ends_building, package_folder, package_sizes, plain, served_address,
};
use crate::process::Ending;
use retreat_forge::{
    ForgeError, Invocation, PlayMode, build_invocations, package_invocation, play_invocation,
};
use std::collections::VecDeque;
use std::path::PathBuf;

/// How many of the last lines are kept and shown.
const LOG_LINES: usize = 400;

/// A way to play, as `game.play <id>` names it.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PlayKind {
    Alone,
    Local,
    Lan,
}

impl PlayKind {
    pub const ALL: [Self; 3] = [Self::Alone, Self::Local, Self::Lan];

    pub fn id(self) -> &'static str {
        match self {
            Self::Alone => "alone",
            Self::Local => "local",
            Self::Lan => "lan",
        }
    }

    pub(crate) fn title(self) -> &'static str {
        match self {
            Self::Alone => "Play alone",
            Self::Local => "Two players on this computer",
            Self::Lan => "Network play in browsers",
        }
    }

    pub(crate) fn description(self) -> &'static str {
        match self {
            Self::Alone => "One window, to look around.",
            Self::Local => "A server and two game windows.",
            Self::Lan => "A server that other devices on your network open in Chrome or Edge.",
        }
    }

    fn mode(self) -> PlayMode {
        match self {
            Self::Alone => PlayMode::Alone {
                game_arguments: Vec::new(),
            },
            Self::Local => PlayMode::Local { port: None },
            Self::Lan => PlayMode::Lan {
                port: None,
                web_port: None,
                address: None,
            },
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TaskKind {
    Build,
    Play(PlayKind),
    /// The game for players, into the project's `dist` folder (package plan P3).
    Package,
}

impl TaskKind {
    /// It builds and ends by itself (no game runs): Cancel, not Stop.
    pub(crate) fn builds(self) -> bool {
        matches!(self, Self::Build | Self::Package)
    }
}

/// What a finished package is.
#[derive(Debug, Clone, PartialEq, Eq)]
pub(crate) struct Packaged {
    pub folder: String,
    /// As the packaging script says them.
    pub sizes: Option<String>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize)]
#[serde(rename_all = "lowercase")]
pub enum TaskStatus {
    Running,
    Succeeded,
    Failed,
    Stopped,
}

/// What a task runs, copied out so that it runs without holding the state.
#[derive(Debug, Clone)]
pub(crate) struct TaskJob {
    pub kind: TaskKind,
    pub folder: PathBuf,
    pub steps: Vec<Invocation>,
}

impl TaskJob {
    /// Refuses what cannot run here (no project any more, a script that is gone, not Windows).
    pub fn new(kind: TaskKind, folder: PathBuf) -> Result<Self, ForgeError> {
        let steps = match kind {
            TaskKind::Build => build_invocations(&folder, false)?,
            TaskKind::Package => vec![package_invocation(&folder, None, cfg!(windows))?],
            TaskKind::Play(play) => {
                vec![play_invocation(&folder, &play.mode(), cfg!(windows))?]
            }
        };
        Ok(Self {
            kind,
            folder,
            steps,
        })
    }
}

#[derive(Debug, Clone)]
pub(crate) struct Task {
    pub kind: TaskKind,
    pub status: TaskStatus,
    /// Set while Cargo is compiling.
    pub progress: Option<Progress>,
    /// The game that is played is running (for network play: the server serves).
    pub up: bool,
    pub log: VecDeque<String>,
    pub problem: Option<String>,
    pub addresses: Vec<String>,
    /// Set by the packaging script's last lines.
    pub packaged: Option<Packaged>,
}

impl Task {
    pub fn started(kind: TaskKind) -> Self {
        Self {
            kind,
            status: TaskStatus::Running,
            progress: None,
            up: false,
            log: VecDeque::new(),
            problem: None,
            addresses: Vec::new(),
            packaged: None,
        }
    }

    /// Takes in one line of output.
    pub fn take(&mut self, line: &str) {
        let line = plain(line);
        if let Some(progress) = cargo_progress(&line) {
            self.progress = Some(progress);
            self.up = false;
            return;
        }
        if line.is_empty() {
            return;
        }
        if ends_building(&line) {
            self.progress = None;
            // Network play compiles more than once; its server prints addresses when it serves.
            self.up = self.kind != TaskKind::Play(PlayKind::Lan);
        }
        if let Some(folder) = package_folder(&line) {
            self.packaged = Some(Packaged {
                folder,
                sizes: None,
            });
        }
        if let (Some(sizes), Some(packaged)) = (package_sizes(&line), &mut self.packaged) {
            packaged.sizes = Some(sizes);
        }
        if let Some(address) = served_address(&line)
            && !self.addresses.contains(&address)
        {
            self.addresses.push(address);
            self.up = true;
        }
        if self.log.len() == LOG_LINES {
            self.log.pop_front();
        }
        self.log.push_back(line);
    }

    /// The task is over: every step ran (`Exited(Some(0))`), one failed, or it was stopped.
    pub fn finish(&mut self, command: &str, result: Result<Ending, ForgeError>) {
        self.progress = None;
        self.addresses.clear();
        if matches!(result, Ok(Ending::Exited(Some(0)))) {
            self.status = TaskStatus::Succeeded;
            return;
        }
        // A failed or stopped package left no finished folder.
        self.packaged = None;
        match result {
            Ok(Ending::Stopped) => self.status = TaskStatus::Stopped,
            Ok(Ending::Exited(code)) => {
                self.status = TaskStatus::Failed;
                let log: Vec<String> = self.log.iter().cloned().collect();
                self.problem = Some(explain(command, code, &log));
            }
            Err(error) => {
                self.status = TaskStatus::Failed;
                self.problem = Some(error.0);
            }
        }
    }

    /// One sentence saying where the task stands.
    pub fn message(&self) -> &'static str {
        let build = self.kind == TaskKind::Build;
        if self.kind == TaskKind::Package {
            return match self.status {
                TaskStatus::Running => "Packaging the game for players…",
                TaskStatus::Succeeded => "The game was packaged.",
                TaskStatus::Failed => "Packaging failed.",
                TaskStatus::Stopped => "Packaging was cancelled.",
            };
        }
        match self.status {
            TaskStatus::Running if build => "Building the game…",
            TaskStatus::Running if !self.up => "Getting the game ready…",
            TaskStatus::Running => "The game is running.",
            TaskStatus::Succeeded if build => "The game was built.",
            TaskStatus::Succeeded => "The game was closed.",
            TaskStatus::Failed if build => "The build failed.",
            TaskStatus::Failed if !self.up => "The game could not start.",
            TaskStatus::Failed => "The game stopped with a problem.",
            TaskStatus::Stopped if build => "The build was cancelled.",
            TaskStatus::Stopped => "The game was stopped.",
        }
    }

    /// What to do or expect next.
    pub fn hint(&self) -> Option<&'static str> {
        use PlayKind::{Alone, Lan, Local};
        match (self.status, self.kind) {
            (TaskStatus::Running, TaskKind::Build) => {
                Some("The first build takes about 10 minutes; later ones are much faster.")
            }
            (TaskStatus::Running, TaskKind::Play(Lan)) if !self.up => Some(
                "The game is built for this computer and for browsers first; the first time takes \
                 about 20 minutes.",
            ),
            (TaskStatus::Running, TaskKind::Play(_)) if !self.up => {
                Some("The game is built first if needed; the first time takes about 10 minutes.")
            }
            (TaskStatus::Running, TaskKind::Play(Alone)) => Some(
                "Click in the game to take the mouse; Escape releases it. Close the game window \
                 or press Stop to end.",
            ),
            (TaskStatus::Running, TaskKind::Play(Local)) => Some(
                "Click in a game window to take the mouse; Escape releases it. Close both windows \
                 or press Stop to end.",
            ),
            (TaskStatus::Running, TaskKind::Play(Lan)) => {
                Some("Open an address below in Chrome or Edge. Press Stop to end the server.")
            }
            (TaskStatus::Succeeded, TaskKind::Build) => Some("Now choose a way to play above."),
            (TaskStatus::Running, TaskKind::Package) => Some(
                "Release builds of the browser game and of the server: the first time takes \
                 about 30 minutes.",
            ),
            (TaskStatus::Succeeded, TaskKind::Package) => Some(
                "Copy this folder to the Windows PC that hosts the game and run start-server.bat \
                 there. Players open the address it prints in Chrome or Edge; its README says more.",
            ),
            _ => None,
        }
    }
}

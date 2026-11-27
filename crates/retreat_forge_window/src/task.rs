//! A build or a game of the current project: what it runs and how it is going.

use crate::explain::explain;
use crate::output::{Progress, cargo_progress, ends_building, plain, served_address};
use crate::process::Ending;
use retreat_forge::{ForgeError, Invocation, PlayMode, build_invocations, play_invocation};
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
    /// Compiling is over: a game that is played is now running.
    pub built: bool,
    pub log: VecDeque<String>,
    pub problem: Option<String>,
    pub addresses: Vec<String>,
}

impl Task {
    pub fn started(kind: TaskKind) -> Self {
        Self {
            kind,
            status: TaskStatus::Running,
            progress: None,
            built: false,
            log: VecDeque::new(),
            problem: None,
            addresses: Vec::new(),
        }
    }

    /// Takes in one line of output.
    pub fn take(&mut self, line: &str) {
        let line = plain(line);
        if let Some(progress) = cargo_progress(&line) {
            self.progress = Some(progress);
            self.built = false;
            return;
        }
        if line.is_empty() {
            return;
        }
        if ends_building(&line) {
            self.progress = None;
            self.built = true;
        }
        if let Some(address) = served_address(&line)
            && !self.addresses.contains(&address)
        {
            self.addresses.push(address);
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
        match result {
            Ok(Ending::Exited(Some(0))) => self.status = TaskStatus::Succeeded,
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
        match self.status {
            TaskStatus::Running if build => "Building the game…",
            TaskStatus::Running if !self.built => "Getting the game ready…",
            TaskStatus::Running => "The game is running.",
            TaskStatus::Succeeded if build => "The game was built.",
            TaskStatus::Succeeded => "The game was closed.",
            TaskStatus::Failed if build => "The build failed.",
            TaskStatus::Failed if !self.built => "The game could not start.",
            TaskStatus::Failed => "The game stopped with a problem.",
            TaskStatus::Stopped if build => "The build was cancelled.",
            TaskStatus::Stopped => "The game was stopped.",
        }
    }
}

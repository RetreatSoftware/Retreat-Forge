//! The command registry: every thing the window can be asked to do, as one line of text
//! `<id> <arguments>`. The last argument is the rest of the line, so paths may hold spaces.

use crate::task::{PlayKind, TaskStatus};
use retreat_forge::ForgeError;
use std::path::PathBuf;

pub struct CommandSpec {
    pub id: &'static str,
    /// The arguments as written after the id.
    pub arguments: &'static str,
    pub help: &'static str,
}

/// Every command. [`parse_command`] knows exactly these.
pub const COMMANDS: &[CommandSpec] = &[
    spec("view.get", "", "show the screen as it is"),
    spec(
        "template.load",
        "[folder]",
        "read a template; none: the default one",
    ),
    spec(
        "option.set",
        "<option> <choice>",
        "take a choice of an option",
    ),
    spec(
        "project.folder",
        "[folder]",
        "where the game goes (full path)",
    ),
    spec(
        "project.name",
        "[name]",
        "the game's name; none: the folder's",
    ),
    spec(
        "project.browse",
        "",
        "ask for the folder with the system's dialog",
    ),
    spec("project.create", "", "create the game"),
    spec(
        "project.open",
        "<folder>",
        "take an existing Forge game as the current one",
    ),
    spec(
        "project.open_browse",
        "",
        "ask for an existing game's folder and open it",
    ),
    spec("game.build", "", "build the current game"),
    spec("game.play", "<alone|local|lan>", "start the current game"),
    spec(
        "game.package",
        "",
        "build the current game for players into its dist folder (Windows)",
    ),
    spec(
        "game.stop",
        "",
        "cancel the build or stop the game, with all it started",
    ),
    spec("wait.idle", "", "wait until nothing is running"),
    spec(
        "wait.log",
        "<text>",
        "wait until the log of the build or game shows this",
    ),
    spec(
        "wait.progress",
        "",
        "wait until the build says how far it is",
    ),
    spec("wait.file", "<path>", "wait until this file exists"),
    spec(
        "job.hold",
        "",
        "keep the next job from starting (for checks)",
    ),
    spec("job.release", "", "let a held job start"),
    spec(
        "snapshot",
        "<name>",
        "write a picture of the screen (script harness)",
    ),
    spec("quit", "", "end the script"),
    spec("assert.choice", "<option> <choice>", "this choice is taken"),
    spec("assert.busy", "<true|false>", "something is running or not"),
    spec(
        "assert.can_create",
        "<true|false>",
        "Create can be pressed or not",
    ),
    spec("assert.created", "<folder>", "this game was created"),
    spec("assert.file", "<path>", "this file exists"),
    spec(
        "assert.game_name",
        "<title>",
        "the game would be called this",
    ),
    spec(
        "assert.problem",
        "<field> <text>",
        "this field shows a problem with this text",
    ),
    spec(
        "assert.no_problem",
        "<field>",
        "this field shows no problem",
    ),
    spec(
        "assert.task",
        "<running|succeeded|failed|stopped>",
        "how the build or game stands",
    ),
    spec(
        "assert.task_problem",
        "<text>",
        "it failed for a reason with this text",
    ),
    spec(
        "assert.can_build",
        "<true|false>",
        "Build can be pressed or not",
    ),
    spec(
        "assert.can_play",
        "<true|false>",
        "playing alone can be started or not",
    ),
    spec(
        "assert.can_package",
        "<true|false>",
        "Package can be pressed or not",
    ),
    spec(
        "assert.packaged",
        "<folder>",
        "the last package went into this folder",
    ),
    spec(
        "assert.can_stop",
        "<true|false>",
        "Cancel or Stop can be pressed or not",
    ),
    spec(
        "assert.still",
        "<file>",
        "this file exists and nothing writes to it any more",
    ),
    spec("assert.project", "<title>", "this game is the current one"),
    spec(
        "assert.create_hint",
        "<text>",
        "beside Create it says why it cannot be pressed",
    ),
    spec(
        "assert.task_hint",
        "<text>",
        "the build or game says what to do next with this text",
    ),
];

const fn spec(id: &'static str, arguments: &'static str, help: &'static str) -> CommandSpec {
    CommandSpec {
        id,
        arguments,
        help,
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Command {
    ViewGet,
    TemplateLoad(Option<PathBuf>),
    OptionSet { option: String, choice: String },
    ProjectFolder(String),
    ProjectName(String),
    ProjectBrowse,
    ProjectCreate,
    ProjectOpen(String),
    ProjectOpenBrowse,
    GameBuild,
    GamePlay(PlayKind),
    GamePackage,
    GameStop,
    WaitIdle,
    WaitLog(String),
    WaitProgress,
    WaitFile(PathBuf),
    JobHold,
    JobRelease,
    Snapshot(String),
    Quit,
    AssertChoice { option: String, choice: String },
    AssertBusy(bool),
    AssertCanCreate(bool),
    AssertCreated(PathBuf),
    AssertFile(PathBuf),
    AssertGameName(String),
    AssertProblem { field: String, text: String },
    AssertNoProblem(String),
    AssertTask(TaskStatus),
    AssertTaskProblem(String),
    AssertCanBuild(bool),
    AssertCanPlay(bool),
    AssertCanPackage(bool),
    AssertPackaged(PathBuf),
    AssertCanStop(bool),
    AssertStill(PathBuf),
    AssertProject(String),
    AssertCreateHint(String),
    AssertTaskHint(String),
}

pub fn parse_command(line: &str) -> Result<Command, ForgeError> {
    let line = line.trim();
    let (id, rest) = line.split_once(' ').unwrap_or((line, ""));
    let rest = rest.trim();
    let Some(spec) = COMMANDS.iter().find(|found| found.id == id) else {
        let known: Vec<&str> = COMMANDS.iter().map(|found| found.id).collect();
        return Err(ForgeError::new(format!(
            "there is no command `{id}`; the commands are: {}",
            known.join(", ")
        )));
    };
    let usage = || ForgeError::new(format!("write: {} {}", spec.id, spec.arguments));
    let none = |command: Command| {
        if rest.is_empty() {
            Ok(command)
        } else {
            Err(usage())
        }
    };
    let one = || {
        if rest.is_empty() {
            Err(usage())
        } else {
            Ok(rest.to_string())
        }
    };
    let two = || {
        rest.split_once(' ')
            .map(|(first, second)| (first.to_string(), second.trim().to_string()))
            .ok_or_else(usage)
    };
    let flag = || match rest {
        "true" => Ok(true),
        "false" => Ok(false),
        _ => Err(usage()),
    };
    match id {
        "view.get" => none(Command::ViewGet),
        "template.load" => Ok(Command::TemplateLoad(
            (!rest.is_empty()).then(|| rest.into()),
        )),
        "option.set" => two().map(|(option, choice)| Command::OptionSet { option, choice }),
        "project.folder" => Ok(Command::ProjectFolder(rest.to_string())),
        "project.name" => Ok(Command::ProjectName(rest.to_string())),
        "project.browse" => none(Command::ProjectBrowse),
        "project.create" => none(Command::ProjectCreate),
        "project.open" => one().map(Command::ProjectOpen),
        "project.open_browse" => none(Command::ProjectOpenBrowse),
        "game.build" => none(Command::GameBuild),
        // `true` is the stand-in the registry test uses for any argument.
        "game.play" => PlayKind::ALL
            .into_iter()
            .find(|kind| kind.id() == rest || (rest == "true" && *kind == PlayKind::Alone))
            .map(Command::GamePlay)
            .ok_or_else(usage),
        "game.package" => none(Command::GamePackage),
        "game.stop" => none(Command::GameStop),
        "wait.idle" => none(Command::WaitIdle),
        "wait.log" => one().map(Command::WaitLog),
        "wait.progress" => none(Command::WaitProgress),
        "wait.file" => one().map(|path| Command::WaitFile(path.into())),
        "job.hold" => none(Command::JobHold),
        "job.release" => none(Command::JobRelease),
        "snapshot" => one().map(Command::Snapshot),
        "quit" => none(Command::Quit),
        "assert.choice" => two().map(|(option, choice)| Command::AssertChoice { option, choice }),
        "assert.busy" => flag().map(Command::AssertBusy),
        "assert.can_create" => flag().map(Command::AssertCanCreate),
        "assert.created" => one().map(|folder| Command::AssertCreated(folder.into())),
        "assert.file" => one().map(|path| Command::AssertFile(path.into())),
        "assert.game_name" => one().map(Command::AssertGameName),
        "assert.problem" => two().map(|(field, text)| Command::AssertProblem { field, text }),
        "assert.no_problem" => one().map(Command::AssertNoProblem),
        "assert.task" => match rest {
            "running" | "true" => Ok(Command::AssertTask(TaskStatus::Running)),
            "succeeded" => Ok(Command::AssertTask(TaskStatus::Succeeded)),
            "failed" => Ok(Command::AssertTask(TaskStatus::Failed)),
            "stopped" => Ok(Command::AssertTask(TaskStatus::Stopped)),
            _ => Err(usage()),
        },
        "assert.task_problem" => one().map(Command::AssertTaskProblem),
        "assert.can_build" => flag().map(Command::AssertCanBuild),
        "assert.can_play" => flag().map(Command::AssertCanPlay),
        "assert.can_package" => flag().map(Command::AssertCanPackage),
        "assert.packaged" => one().map(|folder| Command::AssertPackaged(folder.into())),
        "assert.can_stop" => flag().map(Command::AssertCanStop),
        "assert.still" => one().map(|path| Command::AssertStill(path.into())),
        "assert.project" => one().map(Command::AssertProject),
        "assert.create_hint" => one().map(Command::AssertCreateHint),
        "assert.task_hint" => one().map(Command::AssertTaskHint),
        _ => Err(ForgeError::new(format!(
            "`{id}` is registered but nothing parses it; add it to parse_command"
        ))),
    }
}

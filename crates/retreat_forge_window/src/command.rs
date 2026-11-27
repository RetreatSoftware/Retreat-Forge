//! The command registry: every thing the window can be asked to do, as one line of text
//! `<id> <arguments>`. The last argument is the rest of the line, so paths may hold spaces.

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
    spec("wait.idle", "", "wait until nothing is running"),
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
    WaitIdle,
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
        "wait.idle" => none(Command::WaitIdle),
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
        _ => Err(ForgeError::new(format!(
            "`{id}` is registered but nothing parses it; add it to parse_command"
        ))),
    }
}

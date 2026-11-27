//! How a project's game is started: alone, on this computer with two windows, or for the local
//! network in browsers. The last two are the project's own `play.bat` and `play-lan.bat`; Forge
//! only starts them. Pure but for looking at the project's files.

use crate::error::ForgeError;
use crate::project::PROJECT_FILE;
use std::path::Path;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum PlayMode {
    /// One window (`cargo run`); `game_arguments` go to the game.
    Alone { game_arguments: Vec<String> },
    /// A server and two client windows.
    Local { port: Option<u16> },
    /// A server that serves the browser game to the local network.
    Lan {
        port: Option<u16>,
        web_port: Option<u16>,
        address: Option<String>,
    },
}

/// A program to run in the project folder.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Invocation {
    pub program: String,
    pub arguments: Vec<String>,
}

impl Invocation {
    fn new(program: &str, arguments: &[&str]) -> Self {
        Self {
            program: program.to_string(),
            arguments: arguments.iter().map(|word| word.to_string()).collect(),
        }
    }

    /// As one would type it.
    pub fn line(&self) -> String {
        format!("{} {}", self.program, self.arguments.join(" "))
    }
}

/// Refuses a folder that holds no Forge project.
pub fn check_project(folder: &Path) -> Result<(), ForgeError> {
    if folder.join(PROJECT_FILE).is_file() {
        return Ok(());
    }
    Err(ForgeError::new(format!(
        "{} is not a game made with Forge (it has no {PROJECT_FILE}); choose the game's own folder",
        folder.display()
    )))
}

/// What to run, one after the other, to build the project's game; `web`: the browser version too.
pub fn build_invocations(folder: &Path, web: bool) -> Result<Vec<Invocation>, ForgeError> {
    check_project(folder)?;
    let mut steps = vec![Invocation::new("cargo", &["build", "--locked"])];
    if web {
        steps.push(Invocation::new("node", &["scripts/web/build.mjs"]));
    }
    Ok(steps)
}

/// The project's own packaging script (package plan P2): it builds the game for players into one
/// folder that runs on another Windows PC. Forge only starts it, so a project packages the same way
/// without Forge.
pub const PACKAGE_SCRIPT: &str = "scripts/package.mjs";

/// What to run to package the project's game into `out` (`None`: the script's own default, `dist`).
/// `windows`: whether this is Windows; the package's server is a Windows program for now.
pub fn package_invocation(
    folder: &Path,
    out: Option<&Path>,
    windows: bool,
) -> Result<Invocation, ForgeError> {
    check_project(folder)?;
    if !windows {
        return Err(ForgeError::new(
            "packaging makes a server for Windows and runs on Windows only for now",
        ));
    }
    if !folder.join(PACKAGE_SCRIPT).is_file() {
        return Err(ForgeError::new(format!(
            "the project has no {PACKAGE_SCRIPT} (it was made before packaging existed, or the \
             file was removed); create the game again with this Forge to package it"
        )));
    }
    let mut arguments = vec![PACKAGE_SCRIPT.to_string()];
    if let Some(out) = out {
        arguments.extend(["--out".to_string(), out.display().to_string()]);
    }
    Ok(Invocation {
        program: "node".to_string(),
        arguments,
    })
}

/// What to run for `mode`. `windows`: whether this is Windows, which the project's server scripts
/// need.
pub fn play_invocation(
    folder: &Path,
    mode: &PlayMode,
    windows: bool,
) -> Result<Invocation, ForgeError> {
    check_project(folder)?;
    let words = |list: &[&str]| list.iter().map(|word| word.to_string()).collect::<Vec<_>>();
    let (script, options) = match mode {
        PlayMode::Alone { game_arguments } => {
            let mut arguments = words(&["run", "--locked"]);
            if !game_arguments.is_empty() {
                arguments.push("--".to_string());
                arguments.extend(game_arguments.iter().cloned());
            }
            return Ok(Invocation {
                program: "cargo".to_string(),
                arguments,
            });
        }
        PlayMode::Local { port } => ("play.bat", vec![("-Port", port.map(|p| p.to_string()))]),
        PlayMode::Lan {
            port,
            web_port,
            address,
        } => (
            "play-lan.bat",
            vec![
                ("-Port", port.map(|p| p.to_string())),
                ("-WebPort", web_port.map(|p| p.to_string())),
                ("-LanAddress", address.clone()),
            ],
        ),
    };
    if !windows {
        return Err(ForgeError::new(format!(
            "{script} runs on Windows only for now; start the server and the clients by hand \
             (the game takes --server, --connect and --serve-web)"
        )));
    }
    if !folder.join(script).is_file() {
        return Err(ForgeError::new(format!(
            "the project has no {script} any more; start its game by hand"
        )));
    }
    // `.\` so that only the project's own file is meant.
    let mut arguments = words(&["/C", &format!(".\\{script}")]);
    for (flag, value) in options {
        if let Some(value) = value {
            // cmd.exe would read these as its own syntax.
            if value.contains(['&', '|', '<', '>', '^', '"', '%', ' ']) {
                return Err(ForgeError::new(format!(
                    "`{value}` is not a usable value for {flag}"
                )));
            }
            arguments.extend([flag.to_string(), value]);
        }
    }
    Ok(Invocation {
        program: "cmd".to_string(),
        arguments,
    })
}

//! The `forge` command line. Everything it does is a function of the library.

use retreat_forge::{
    CreateRequest, ForgeError, Invocation, PlayMode, Template, build_invocations, create,
    default_template_folder, package_invocation, play_invocation,
};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};

const USAGE: &str = "Retreat Forge: make a game from a selection of modules.

  forge options [--template <folder>]
      what can be chosen
  forge create <folder> [--name <name>] [--set <option>=<choice>]... [--template <folder>]
      make a project in a new or empty folder; options not set take their default
  forge build <folder> [--web]
      build the project's game; --web builds the browser version too
  forge run <folder> [-- <game arguments>]
      play alone, in one window
  forge run <folder> --local [--port <udp port>]
      a server and two client windows on this computer (Windows)
  forge run <folder> --lan [--port <udp port>] [--web-port <tcp port>] [--lan-address <ip>]
      serve the browser game to the local network (Windows); Ctrl+C stops it
  forge package <folder> [--out <folder>]
      build the game for players into one folder (default: dist in the project) that runs on
      another Windows PC: release builds, takes long; needs wasm-opt (Windows)

The template is the Retreat-Arena folder: --template, else the RETREAT_TEMPLATE environment
variable, else the folder next to Retreat-Forge.";

/// The parts of a command line.
#[derive(Debug, Default)]
struct Arguments {
    command: String,
    folder: Option<PathBuf>,
    name: Option<String>,
    choices: Vec<(String, String)>,
    template: Option<PathBuf>,
    web: bool,
    local: bool,
    lan: bool,
    port: Option<u16>,
    web_port: Option<u16>,
    lan_address: Option<String>,
    /// `package --out`: where the package goes.
    out: Option<PathBuf>,
    /// What follows `--`, for the game itself.
    game: Vec<String>,
}

fn parse(mut words: impl Iterator<Item = String>) -> Result<Arguments, ForgeError> {
    let mut arguments = Arguments {
        command: words.next().unwrap_or_default(),
        ..Default::default()
    };
    while let Some(word) = words.next() {
        let mut value = |flag: &str| {
            words
                .next()
                .ok_or_else(|| ForgeError::new(format!("{flag} needs a value after it")))
        };
        let allowed = |commands: &[&str]| {
            if commands.contains(&arguments.command.as_str()) {
                Ok(())
            } else {
                Err(ForgeError::new(format!(
                    "`{}` does not take `{word}`",
                    arguments.command
                )))
            }
        };
        let number = |flag: &str, text: String| {
            text.parse::<u16>()
                .ok()
                .filter(|port| *port > 0)
                .ok_or_else(|| {
                    ForgeError::new(format!("{flag} needs a port from 1 to 65535, not `{text}`"))
                })
        };
        match word.as_str() {
            "--" => {
                allowed(&["run"])?;
                arguments.game = words.by_ref().collect();
            }
            "--local" => {
                allowed(&["run"])?;
                arguments.local = true;
            }
            "--lan" => {
                allowed(&["run"])?;
                arguments.lan = true;
            }
            "--port" => {
                allowed(&["run"])?;
                arguments.port = Some(number("--port", value("--port")?)?);
            }
            "--web-port" => {
                allowed(&["run"])?;
                arguments.web_port = Some(number("--web-port", value("--web-port")?)?);
            }
            "--lan-address" => {
                allowed(&["run"])?;
                arguments.lan_address = Some(value("--lan-address")?);
            }
            "--template" => {
                allowed(&["options", "create"])?;
                arguments.template = Some(value("--template")?.into());
            }
            "--name" => {
                allowed(&["create"])?;
                arguments.name = Some(value("--name")?);
            }
            "--set" => {
                allowed(&["create"])?;
                let pair = value("--set")?;
                let (option, choice) = pair.split_once('=').ok_or_else(|| {
                    ForgeError::new(format!("write --set <option>=<choice>, not `{pair}`"))
                })?;
                arguments
                    .choices
                    .push((option.to_string(), choice.to_string()));
            }
            "--out" => {
                allowed(&["package"])?;
                arguments.out = Some(value("--out")?.into());
            }
            "--web" => {
                allowed(&["build"])?;
                arguments.web = true;
            }
            _ if !word.starts_with('-') && arguments.folder.is_none() => {
                allowed(&["create", "build", "run", "package"])?;
                arguments.folder = Some(word.into());
            }
            _ => {
                return Err(ForgeError::new(format!("unexpected `{word}`\n\n{USAGE}")));
            }
        }
    }
    Ok(arguments)
}

fn template_folder(asked: Option<PathBuf>) -> PathBuf {
    asked.unwrap_or_else(default_template_folder)
}

fn print_options(template: &Template) {
    println!("Options of the `{}` template:", template.spec.template);
    for option in &template.spec.options {
        println!("\n  {} ({})", option.id, option.title);
        for choice in &option.choices {
            let default = if choice.id == option.default {
                " [default]"
            } else {
                ""
            };
            println!(
                "    {}={:<10} {}{default}",
                option.id, choice.id, choice.title
            );
        }
    }
}

/// Runs a tool in the project folder, showing its output.
fn run_in(folder: &Path, tool: &str, arguments: &[&str]) -> Result<(), ForgeError> {
    let line = format!("{tool} {}", arguments.join(" "));
    let status = Command::new(tool)
        .args(arguments)
        .current_dir(folder)
        .status()
        .map_err(|error| ForgeError::new(format!("cannot run `{tool}` ({error}); install it")))?;
    if status.success() {
        Ok(())
    } else {
        Err(ForgeError::new(format!(
            "`{line}` failed in {}; its messages are above",
            folder.display()
        )))
    }
}

fn build(folder: &Path, web: bool) -> Result<(), ForgeError> {
    for step in build_invocations(folder, web)? {
        run_invocation(folder, &step)?;
    }
    Ok(())
}

fn run_invocation(folder: &Path, invocation: &Invocation) -> Result<(), ForgeError> {
    let words: Vec<&str> = invocation.arguments.iter().map(String::as_str).collect();
    run_in(folder, &invocation.program, &words)
}

/// The way to play that the flags ask for; a flag that does not belong to it is refused.
fn play_mode(arguments: &Arguments) -> Result<PlayMode, ForgeError> {
    let refuse = |problem: &str| Err(ForgeError::new(problem));
    if arguments.local && arguments.lan {
        return refuse("choose --local or --lan, not both");
    }
    if !arguments.lan && (arguments.web_port.is_some() || arguments.lan_address.is_some()) {
        return refuse("--web-port and --lan-address go with --lan");
    }
    if !arguments.game.is_empty() && (arguments.local || arguments.lan) {
        return refuse("arguments after `--` go to a game played alone");
    }
    if arguments.lan {
        Ok(PlayMode::Lan {
            port: arguments.port,
            web_port: arguments.web_port,
            address: arguments.lan_address.clone(),
        })
    } else if arguments.local {
        Ok(PlayMode::Local {
            port: arguments.port,
        })
    } else if arguments.port.is_some() {
        refuse("--port goes with --local or --lan")
    } else {
        Ok(PlayMode::Alone {
            game_arguments: arguments.game.clone(),
        })
    }
}

fn run(arguments: Arguments) -> Result<(), ForgeError> {
    let folder = || {
        arguments
            .folder
            .clone()
            .ok_or_else(|| ForgeError::new(format!("name the project's folder\n\n{USAGE}")))
    };
    match arguments.command.as_str() {
        "options" => {
            print_options(&Template::load(&template_folder(
                arguments.template.clone(),
            ))?);
        }
        "create" => {
            let folder = folder()?;
            let selection = create(&CreateRequest {
                template: &template_folder(arguments.template.clone()),
                folder: &folder,
                name: arguments.name.as_deref(),
                choices: &arguments.choices,
            })?;
            let chosen: Vec<String> = selection
                .choices
                .iter()
                .map(|(option, choice)| format!("{option}={choice}"))
                .collect();
            println!("Created {} ({}).", folder.display(), chosen.join(", "));
            println!("Next: forge build {}", folder.display());
        }
        "build" => {
            let folder = folder()?;
            build(&folder, arguments.web)?;
            println!("Built. To play: `cargo run` in {}", folder.display());
        }
        "run" => {
            let folder = folder()?;
            let invocation = play_invocation(&folder, &play_mode(&arguments)?, cfg!(windows))?;
            run_invocation(&folder, &invocation)?;
        }
        "package" => {
            let folder = folder()?;
            let invocation = package_invocation(&folder, arguments.out.as_deref(), cfg!(windows))?;
            run_invocation(&folder, &invocation)?;
        }
        "" | "help" | "--help" | "-h" => println!("{USAGE}"),
        other => {
            return Err(ForgeError::new(format!(
                "there is no command `{other}`\n\n{USAGE}"
            )));
        }
    }
    Ok(())
}

fn main() -> ExitCode {
    match parse(std::env::args().skip(1)).and_then(run) {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            eprintln!("forge: {error}");
            ExitCode::FAILURE
        }
    }
}

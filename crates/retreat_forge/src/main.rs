//! The `forge` command line. Everything it does is a function of the library.

use retreat_forge::{CreateRequest, ForgeError, PROJECT_FILE, Template, create};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};

const USAGE: &str = "Retreat Forge: make a game from a selection of modules.

  forge options [--template <folder>]
      what can be chosen
  forge create <folder> [--name <name>] [--set <option>=<choice>]... [--template <folder>]
      make a project in a new or empty folder; options not set take their default
  forge build <folder> [--web]
      build the project's game; --web builds the browser version too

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
        match word.as_str() {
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
            "--web" => {
                allowed(&["build"])?;
                arguments.web = true;
            }
            _ if !word.starts_with('-') && arguments.folder.is_none() => {
                allowed(&["create", "build"])?;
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
    asked
        .or_else(|| std::env::var_os("RETREAT_TEMPLATE").map(PathBuf::from))
        .unwrap_or_else(|| Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../Retreat-Arena"))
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
    if !folder.join(PROJECT_FILE).is_file() {
        return Err(ForgeError::new(format!(
            "{} is not a Forge project (no {PROJECT_FILE}); make one with `forge create`",
            folder.display()
        )));
    }
    run_in(folder, "cargo", &["build", "--locked"])?;
    if web {
        run_in(folder, "node", &["scripts/web/build.mjs"])?;
    }
    Ok(())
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

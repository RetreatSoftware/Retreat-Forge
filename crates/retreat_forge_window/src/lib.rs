//! The Forge window without the window: its commands, its state and what the screen shows. Every
//! button and field of the UI sends one command line to [`Session::dispatch`] and draws the [`View`]
//! it gets back, so a script can do everything a person can. Rules about games come from
//! `retreat_forge` and the template; this crate holds no list of options or modules.
//!
//! The hosts are the desktop app (`retreat_forge_app`) and the script runner
//! (`forge-window-script`).

mod assertions;
mod command;
mod model;
mod script;
mod session;
mod view;

pub use command::{COMMANDS, Command, CommandSpec, parse_command};
pub use script::run_script;
pub use session::{Response, Session};
pub use view::{ChoiceView, CreatedView, OptionView, Problems, View};

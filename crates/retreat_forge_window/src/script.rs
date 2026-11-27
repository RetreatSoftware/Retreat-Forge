//! A command script: one command per line, `#` starts a comment line, `{work}` stands for a folder
//! the script may write in. It stops at the first refused command or failed assertion.

use crate::command::{Command, parse_command};
use crate::session::Session;
use retreat_forge::ForgeError;
use std::path::Path;

/// Runs `text` (named `script` in errors) on `session`. `snapshot` writes nothing here; the browser
/// harness (`scripts/window/check.mjs`) takes the pictures.
pub fn run_script(
    session: &Session,
    script: &str,
    text: &str,
    work: &Path,
) -> Result<(), ForgeError> {
    let work = work.display().to_string();
    for (index, line) in text.lines().enumerate() {
        let line = line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        let line = line.replace("{work}", &work);
        let response = session.dispatch(&line);
        if let Some(error) = response.error {
            return Err(ForgeError::new(format!(
                "{script}:{}: `{line}`: {error}",
                index + 1
            )));
        }
        if parse_command(&line)? == Command::Quit {
            break;
        }
    }
    Ok(())
}

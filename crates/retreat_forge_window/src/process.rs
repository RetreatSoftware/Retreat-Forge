//! Runs a program and everything it starts as one unit, so that it can be ended as one: on
//! Windows a job object, which the system also empties when this program dies for any reason;
//! elsewhere a process group. Output arrives line by line while it runs.

use process_wrap::std::{ChildWrapper, CommandWrap, KillOnDrop};
use retreat_forge::{ForgeError, Invocation};
use std::io::Read;
use std::path::Path;
use std::process::Stdio;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::mpsc::{self, RecvTimeoutError, Sender};
use std::thread;
use std::time::{Duration, Instant};

/// How often a quiet program is looked at: has it ended, or is it to be ended.
const LOOK_EVERY: Duration = Duration::from_millis(50);
/// How long the last output is waited for once every process was ended.
const LAST_OUTPUT: Duration = Duration::from_secs(5);

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) enum Ending {
    /// The program ended by itself. `None`: without an exit code.
    Exited(Option<i32>),
    /// It was ended because `stop` became true.
    Stopped,
}

/// Variables this program's own `cargo run` may have set, which would change how the game builds
/// or where it looks for its files.
fn is_inherited(name: &str) -> bool {
    (name.starts_with("CARGO") && name != "CARGO_HOME")
        || name == "RUSTUP_TOOLCHAIN"
        || name == "BEVY_ASSET_ROOT"
}

fn spawn(folder: &Path, invocation: &Invocation) -> std::io::Result<Box<dyn ChildWrapper>> {
    let mut command = CommandWrap::with_new(&invocation.program, |command| {
        command
            .args(&invocation.arguments)
            .current_dir(folder)
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped());
        for (name, _) in std::env::vars_os() {
            if name.to_str().is_some_and(is_inherited) {
                command.env_remove(name);
            }
        }
        // Cargo draws its progress line only for a terminal unless told to.
        command
            .env("CARGO_TERM_PROGRESS_WHEN", "always")
            .env("CARGO_TERM_PROGRESS_WIDTH", "100")
            .env("CARGO_TERM_COLOR", "never");
    });
    command.wrap(KillOnDrop);
    #[cfg(windows)]
    {
        // No console window of its own beside the app.
        const CREATE_NO_WINDOW: u32 = 0x0800_0000;
        command.wrap(process_wrap::std::CreationFlags(CREATE_NO_WINDOW));
        command.wrap(process_wrap::std::JobObject);
    }
    #[cfg(unix)]
    command.wrap(process_wrap::std::ProcessGroup::leader());
    command.spawn()
}

/// Sends each line of `from` (ended by `\n` or, as progress lines are, by `\r`).
fn read_lines(mut from: impl Read + Send + 'static, into: Sender<String>) {
    thread::spawn(move || {
        let mut pending = Vec::new();
        let mut block = [0u8; 4096];
        let send = |bytes: &mut Vec<u8>| {
            if !bytes.is_empty() {
                // Nobody listening any more is not a problem of this thread.
                let _ = into.send(String::from_utf8_lossy(bytes).into_owned());
                bytes.clear();
            }
        };
        while let Ok(read @ 1..) = from.read(&mut block) {
            for &byte in &block[..read] {
                if byte == b'\n' || byte == b'\r' {
                    send(&mut pending);
                } else {
                    pending.push(byte);
                }
            }
        }
        send(&mut pending);
    });
}

/// Ends every process of the unit and waits until they are gone.
fn end_all(child: &mut Box<dyn ChildWrapper>) -> Result<(), ForgeError> {
    // A unit that is already empty cannot be signalled; the wait below is what counts.
    let _ = child.start_kill();
    child.wait().map(|_| ()).map_err(|error| {
        ForgeError::new(format!(
            "could not end the programs that were started: {error}"
        ))
    })
}

/// Runs `invocation` in `folder` until it ends or `stop` becomes true. Either way nothing it
/// started is left running when this returns.
pub(crate) fn run_tree(
    folder: &Path,
    invocation: &Invocation,
    stop: &AtomicBool,
    mut on_line: impl FnMut(&str),
) -> Result<Ending, ForgeError> {
    let mut child = spawn(folder, invocation).map_err(|error| {
        ForgeError::new(format!(
            "cannot start `{}` ({error}). Install it, then start Forge again",
            invocation.program
        ))
    })?;
    let (sender, lines) = mpsc::channel();
    if let Some(out) = child.stdout().take() {
        read_lines(out, sender.clone());
    }
    if let Some(errors) = child.stderr().take() {
        read_lines(errors, sender.clone());
    }
    drop(sender);

    let ending = loop {
        if stop.load(Ordering::SeqCst) {
            break Ending::Stopped;
        }
        match lines.recv_timeout(LOOK_EVERY) {
            Ok(line) => on_line(&line),
            Err(RecvTimeoutError::Timeout) => {}
            // Both pipes closed: only the exit is left to see.
            Err(RecvTimeoutError::Disconnected) => thread::sleep(LOOK_EVERY),
        }
        // The program itself, not the unit: what it leaves behind is ended below.
        let exited = child.inner_mut().try_wait().map_err(|error| {
            ForgeError::new(format!("lost track of `{}`: {error}", invocation.program))
        })?;
        if let Some(status) = exited {
            break Ending::Exited(status.code());
        }
    };
    end_all(&mut child)?;
    let deadline = Instant::now() + LAST_OUTPUT;
    while let Ok(line) = lines.recv_timeout(deadline.saturating_duration_since(Instant::now())) {
        on_line(&line);
    }
    Ok(ending)
}

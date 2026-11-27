//! The window without a window, for checks.
//!
//!   forge-window-script --work <folder> <script>...   run command scripts, each on a fresh window,
//!                                                     with the fixture games copied into <folder>
//!   forge-window-script --serve                       one command line in, one JSON answer out

use retreat_forge_window::{Session, prepare_work, run_script};
use std::io::{BufRead, Write};
use std::path::{Path, PathBuf};
use std::process::ExitCode;

const USAGE: &str = "usage: forge-window-script --serve | --work <folder> <script>...";

fn serve() -> Result<(), String> {
    let session = Session::new(None);
    let mut out = std::io::stdout();
    for line in std::io::stdin().lock().lines() {
        let line = line.map_err(|error| format!("cannot read a command: {error}"))?;
        let answer = serde_json::to_string(&session.dispatch(&line))
            .map_err(|error| format!("cannot write the answer: {error}"))?;
        writeln!(out, "{answer}")
            .and_then(|()| out.flush())
            .map_err(|error| format!("cannot write the answer: {error}"))?;
    }
    // The harness went away: nothing this window started may stay.
    session.shutdown();
    Ok(())
}

fn scripts(work: PathBuf, scripts: &[String]) -> Result<(), String> {
    let fixtures =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../scripts/verify/window/fixtures");
    prepare_work(&fixtures, &work).map_err(|error| error.0)?;
    for script in scripts {
        let text = std::fs::read_to_string(script)
            .map_err(|error| format!("cannot read {script}: {error}"))?;
        let session = Session::new(None);
        let result = run_script(&session, script, &text, &work);
        session.shutdown();
        result.map_err(|error| error.0)?;
        println!("forge-window-script: PASS {script}");
    }
    Ok(())
}

fn main() -> ExitCode {
    let arguments: Vec<String> = std::env::args().skip(1).collect();
    let result = match arguments.as_slice() {
        [serving] if serving == "--serve" => serve(),
        [flag, work, rest @ ..] if flag == "--work" && !rest.is_empty() => {
            scripts(work.into(), rest)
        }
        _ => Err(USAGE.to_string()),
    };
    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            eprintln!("forge-window-script: {error}");
            ExitCode::FAILURE
        }
    }
}

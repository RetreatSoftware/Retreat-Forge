//! Why a build or a game failed, in plain words, from what it printed. Pure. The full log is on
//! the screen beside it, so this says what to do and quotes at most one line.

/// A known cause: any of `signs` in a line, and what to tell the person.
struct Cause {
    signs: &'static [&'static str],
    advice: &'static str,
}

/// The first that matches wins, so the specific ones come first.
const CAUSES: &[Cause] = &[
    Cause {
        signs: &["not enough space on the disk", "No space left on device"],
        advice: "The disk is full. Free some space (a game needs several GB to build) and try again.",
    },
    Cause {
        signs: &[
            "failed to fetch",
            "Could not resolve host",
            "network failure",
            "failed to download",
            "spurious network error",
        ],
        advice: "Downloading the game's building blocks failed. Check the internet connection and \
                 try again.",
    },
    Cause {
        signs: &["linker `link.exe` not found", "linker `cc` not found"],
        advice: "Rust cannot find the system's linker. Install the C++ build tools (on Windows: \
                 Visual Studio Build Tools) and try again.",
    },
    Cause {
        signs: &[
            "because --locked was passed",
            "needs to be updated but --locked",
        ],
        advice: "The game's Cargo.lock no longer matches its Cargo.toml. If you changed the \
                 dependencies, run `cargo build` once in the game's folder.",
    },
    Cause {
        signs: &["failed to remove file", "being used by another process"],
        advice: "A file of the game is in use, usually because the game is still running. Close \
                 it and try again.",
    },
    Cause {
        signs: &[
            "did not start listening on port",
            "is port ",
            "address already in use",
        ],
        advice: "The game's server could not start. Another server is probably still running on \
                 the same port: close it and try again.",
    },
];

/// The first line of what the project's packaging script prints when tools are missing; the
/// commands that add them follow, one per line. The script is the one place that knows what
/// packaging needs.
const PACKAGE_TOOLS_SIGN: &str = "package: packaging needs more tools.";

/// Missing packaging tools with their commands, when the log says so.
fn missing_package_tools(log: &[String]) -> Option<String> {
    let start = log
        .iter()
        .position(|line| line.starts_with(PACKAGE_TOOLS_SIGN))?;
    let commands: Vec<&str> = log[start + 1..]
        .iter()
        .map(|line| line.trim())
        .filter(|line| !line.is_empty())
        .collect();
    Some(format!(
        "Packaging needs more tools. Run these in a terminal, then press Package again:\n{}",
        commands.join("\n")
    ))
}

/// Compiler errors: `error[E0308]: ...` and the summary Cargo ends with.
const COMPILE_SIGNS: &[&str] = &["error[E", "error: could not compile"];

pub fn explain(command: &str, code: Option<i32>, log: &[String]) -> String {
    let has = |signs: &[&str]| {
        log.iter()
            .any(|line| signs.iter().any(|sign| line.contains(sign)))
    };
    if let Some(tools) = missing_package_tools(log) {
        return tools;
    }
    if let Some(cause) = CAUSES.iter().find(|cause| has(cause.signs)) {
        return cause.advice.to_string();
    }
    let first_error = log.iter().find(|line| line.starts_with("error"));
    if has(COMPILE_SIGNS) {
        return format!(
            "The game's code does not compile. The first error is:\n{}\nThe log shows where.",
            first_error.map_or("(see the log)", String::as_str)
        );
    }
    let code = code.map_or_else(|| "no exit code".to_string(), |code| format!("code {code}"));
    let first = first_error.map_or_else(String::new, |line| format!("\n{line}"));
    format!("`{command}` failed ({code}). The log shows what it said.{first}")
}

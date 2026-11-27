//! What the lines of a build or a game say. Pure.

/// How far Cargo is.
#[derive(Debug, Clone, PartialEq, Eq, serde::Serialize)]
pub struct Progress {
    pub done: u32,
    pub total: u32,
    /// What is being compiled now, as Cargo names it.
    pub what: String,
}

/// A line without terminal control sequences (`ESC [ ... letter`).
pub fn plain(line: &str) -> String {
    let mut kept = String::with_capacity(line.len());
    let mut characters = line.chars();
    while let Some(character) = characters.next() {
        if character == '\u{1b}' {
            for next in characters.by_ref() {
                if next.is_ascii_alphabetic() {
                    break;
                }
            }
        } else {
            kept.push(character);
        }
    }
    kept.trim_end().to_string()
}

/// Cargo's progress line: `Building [===>   ] 12/345: serde, bevy_ecs(build)`.
pub fn cargo_progress(line: &str) -> Option<Progress> {
    let rest = line.trim_start().strip_prefix("Building [")?;
    let (_, counts) = rest.split_once(']')?;
    let counts = counts.trim_start();
    let (counts, what) = counts.split_once(':').unwrap_or((counts, ""));
    let (done, total) = counts.trim().split_once('/')?;
    Some(Progress {
        done: done.parse().ok()?,
        total: total.parse().ok()?,
        what: what.trim().to_string(),
    })
}

/// Cargo has nothing left to compile.
pub fn ends_building(line: &str) -> bool {
    line.trim_start().starts_with("Finished `")
}

/// The folder the project's packaging script made: `package: folder: <path>`.
pub fn package_folder(line: &str) -> Option<String> {
    let folder = line.strip_prefix("package: folder: ")?.trim();
    (!folder.is_empty()).then(|| folder.to_string())
}

/// What the packaging script says of the sizes once it is done: `package: done: <sizes>`.
pub fn package_sizes(line: &str) -> Option<String> {
    let sizes = line.strip_prefix("package: done: ")?.trim();
    (!sizes.is_empty()).then(|| sizes.to_string())
}

/// An address the game's server prints for browsers.
pub fn served_address(line: &str) -> Option<String> {
    let (_, rest) = line.split_once("retreat-web: ")?;
    let url = rest.split_whitespace().last()?;
    if !url.starts_with("https://") {
        return None;
    }
    if rest.starts_with("players on this network open ") {
        Some(format!("Other devices on your network: {url}"))
    } else if rest.starts_with("on this computer: ") {
        Some(format!("This computer: {url}"))
    } else {
        None
    }
}

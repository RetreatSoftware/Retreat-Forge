//! Plays like a game that has a server and windows: each process keeps writing its heartbeat.
//! `tiny_game [role]` starts a child (`<role>_child`) unless it is one.

use std::io::Write;
use std::time::Duration;

/// Adds to `file` ten times a second, for at most two minutes, so that a script can tell whether
/// this process still runs (`assert.still`) and a leaked one ends by itself.
fn beat(file: &str) {
    for _ in 0..1200 {
        let mut opened = std::fs::OpenOptions::new()
            .create(true)
            .append(true)
            .open(file)
            .expect("the heartbeat file opens");
        opened.write_all(b".").expect("the heartbeat is written");
        std::thread::sleep(Duration::from_millis(100));
    }
}

fn main() {
    let role = std::env::args().nth(1).unwrap_or_else(|| "game".to_string());
    if !role.ends_with("_child") {
        std::process::Command::new(std::env::current_exe().expect("this program"))
            .arg(format!("{role}_child"))
            .spawn()
            .expect("the child starts");
    }
    println!("tiny game running as {role}");
    beat(&format!("heartbeat_{role}.txt"));
}

//! A build that takes long: Cargo runs this, and this runs a child. Both keep writing a
//! heartbeat into the project folder.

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
    if std::env::args().nth(1).as_deref() == Some("child") {
        return beat("heartbeat_build_child.txt");
    }
    std::process::Command::new(std::env::current_exe().expect("this program"))
        .arg("child")
        .spawn()
        .expect("the child starts");
    beat("heartbeat_build.txt");
}

//! The desktop window: a web view of `ui/` and one call into it, `dispatch`, which runs a command
//! line on the session and answers with the screen. The only thing added here is the system's folder
//! dialog.

// A window program: no console window beside it in release builds.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

use retreat_forge_window::{Response, Session};
use tauri::{AppHandle, RunEvent, State};
use tauri_plugin_dialog::DialogExt;

/// Off the window's thread (`async`), because `wait.idle` and the dialog wait.
#[tauri::command(async)]
fn dispatch(app: AppHandle, session: State<'_, Session>, line: String) -> Response {
    let response = session.dispatch(&line);
    let Some(command) = response.pick_folder else {
        return response;
    };
    let title = if command == "project.open" {
        "The folder of the game to open"
    } else {
        "Folder for the new game (new or empty)"
    };
    let picked = app
        .dialog()
        .file()
        .set_title(title)
        .blocking_pick_folder()
        .and_then(|folder| folder.into_path().ok());
    match picked {
        Some(folder) => session.dispatch(&format!("{command} {}", folder.display())),
        // Closed without choosing.
        None => session.dispatch("view.get"),
    }
}

fn main() {
    let session = Session::new(None);
    let app = tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .manage(session.clone())
        .invoke_handler(tauri::generate_handler![dispatch])
        .build(tauri::generate_context!())
        .unwrap_or_else(|error| {
            eprintln!("forge-app: the window could not start: {error}");
            std::process::exit(1);
        });
    app.run(move |_, event| {
        // Closing the window ends the build or game it started.
        if matches!(event, RunEvent::Exit) {
            session.shutdown();
        }
    });
}

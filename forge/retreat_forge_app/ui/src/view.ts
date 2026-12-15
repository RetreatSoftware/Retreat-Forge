// What the backend answers. Mirrors `View` and `Response` of `retreat_forge_window` (view.rs,
// session.rs); the script checks fail if the screen no longer matches.

export interface Choice {
  id: string;
  title: string;
  selected: boolean;
}

export interface Option {
  id: string;
  title: string;
  choices: Choice[];
}

export interface PlayWay {
  id: string;
  title: string;
  description: string;
  can_start: boolean;
}

export interface Task {
  status: "running" | "succeeded" | "failed" | "stopped";
  message: string;
  /** What to do or expect next. */
  hint: string | null;
  progress: { done: number; total: number; what: string } | null;
  addresses: string[];
  problem: string | null;
  /** Set once a package for players is finished. */
  package: { folder: string; sizes: string | null } | null;
  log: string[];
}

export interface View {
  options: Option[];
  folder: string;
  name: string;
  game_name: string | null;
  problems: {
    template: string | null;
    options: string | null;
    folder: string | null;
    name: string | null;
    create: string | null;
    open: string | null;
  };
  can_create: boolean;
  create_hint: string | null;
  busy: boolean;
  creating: boolean;
  created: string | null;
  can_open: boolean;
  project: { folder: string; title: string; choices: string[] } | null;
  can_build: boolean;
  play: PlayWay[];
  can_package: boolean;
  /** Beside the Package button: what it makes, or why it cannot here. */
  package_note: string;
  /** What the stop button says; null: nothing to stop. */
  stop: string | null;
  task: Task | null;
}

export interface Response {
  view: View;
  error: string | null;
  pick_folder: string | null;
}

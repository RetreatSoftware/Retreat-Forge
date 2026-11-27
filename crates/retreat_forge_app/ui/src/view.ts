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
  };
  can_create: boolean;
  busy: boolean;
  created: { folder: string; choices: string[] } | null;
}

export interface Response {
  view: View;
  error: string | null;
  pick_folder: boolean;
}

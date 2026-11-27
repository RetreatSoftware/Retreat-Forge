// Draws the "Build, play and package" part of a `View`. Decides nothing.

import { element, list, say } from "./dom.js";
import type { PlayWay, Task, View } from "./view.js";

/** One button with its explanation per way of playing, however many there are. */
function playWay(way: PlayWay): HTMLDivElement {
  const row = document.createElement("div");
  row.className = "actions";
  const button = document.createElement("button");
  button.type = "button";
  button.dataset.command = `game.play ${way.id}`;
  button.textContent = way.title;
  const description = document.createElement("p");
  description.className = "hint";
  description.textContent = way.description;
  row.append(button, description);
  return row;
}

let shownWays = "";

function renderWays(ways: PlayWay[]): void {
  const container = element("play-ways");
  // Rebuilt only when the ways themselves change, so that keyboard focus survives.
  const shape = JSON.stringify(ways.map((way) => [way.id, way.title, way.description]));
  if (shape !== shownWays) {
    shownWays = shape;
    container.replaceChildren(...ways.map(playWay));
  }
  container.querySelectorAll("button").forEach((button, index) => {
    button.disabled = !ways[index].can_start;
  });
}

function renderLog(lines: string[]): void {
  const log = element("log");
  const text = lines.join("\n");
  log.hidden = text === "";
  if (log.textContent === text) return;
  // Follow the newest line unless the user scrolled up to read.
  const follows = log.scrollTop + log.clientHeight >= log.scrollHeight - 4;
  log.textContent = text;
  if (follows) log.scrollTop = log.scrollHeight;
}

function renderTask(task: Task, stop: string | null): void {
  say("task-message", task.message);
  say("task-hint", task.hint);
  const button = element<HTMLButtonElement>("stop");
  button.hidden = stop === null;
  button.textContent = stop ?? "";

  const progress = element<HTMLProgressElement>("progress");
  progress.hidden = task.progress === null;
  if (task.progress) {
    progress.max = task.progress.total;
    progress.value = task.progress.done;
  }
  const what = task.progress?.what ? `: ${task.progress.what}` : "";
  say("progress-text", task.progress && `${task.progress.done} of ${task.progress.total} parts${what}`);

  list("addresses", task.addresses);
  element("certificate").hidden = task.addresses.length === 0;
  element("package-result").hidden = task.package === null;
  say("package-folder", task.package?.folder ?? null);
  say("package-sizes", task.package?.sizes ?? null);
  say("task-problem", task.problem);
  renderLog(task.log);
}

let shownProject = "";
let shownStatus = "";

export function renderPlay(view: View): void {
  const project = view.project;
  element("play").hidden = project === null;
  say("project-title", project?.title ?? null);
  say("project-folder", project?.folder ?? null);
  list("project-choices", project?.choices ?? []);
  element<HTMLButtonElement>("build").disabled = !view.can_build;
  renderWays(view.play);
  element<HTMLButtonElement>("package").disabled = !view.can_package;
  say("package-note", view.package_note);
  element("task").hidden = view.task === null;
  if (view.task) renderTask(view.task, view.stop);
  // A game that was just created or opened is brought into view with its buttons, and so is a
  // build or game that starts or ends. Once each.
  if ((project?.folder ?? "") !== shownProject) {
    shownProject = project?.folder ?? "";
    if (project) element("play").scrollIntoView({ block: "nearest" });
  }
  const status = view.task?.status ?? "";
  if (status !== shownStatus) {
    shownStatus = status;
    if (status) element("task").scrollIntoView({ block: "nearest" });
  }
}

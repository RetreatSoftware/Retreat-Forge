// Draws a `View`. Decides nothing: what is shown, wrong or disabled comes from the view.

import { renderPlay } from "./render_play.js";
import { element, reveal, say } from "./dom.js";
import type { Option, View } from "./view.js";

/** One group of radio buttons per option, however many there are. */
function optionGroup(option: Option): HTMLFieldSetElement {
  const group = document.createElement("fieldset");
  const title = document.createElement("legend");
  title.textContent = option.title;
  group.append(title);
  for (const choice of option.choices) {
    const label = document.createElement("label");
    label.className = "choice";
    const button = document.createElement("input");
    button.type = "radio";
    button.name = option.id;
    button.dataset.command = `option.set ${option.id} ${choice.id}`;
    const text = document.createElement("span");
    text.textContent = choice.title;
    label.append(button, text);
    group.append(label);
  }
  return group;
}

let shownOptions = "";

function renderOptions(view: View): void {
  const container = element("options");
  // Rebuilt only when the options themselves change, so that keyboard focus survives a choice.
  const shape = JSON.stringify(view.options.map((o) => [o.id, o.title, o.choices.map((c) => [c.id, c.title])]));
  if (shape !== shownOptions) {
    shownOptions = shape;
    container.replaceChildren(...view.options.map(optionGroup));
  }
  const buttons = container.querySelectorAll<HTMLInputElement>("input[type=radio]");
  const choices = view.options.flatMap((option) => option.choices);
  buttons.forEach((button, index) => {
    button.checked = choices[index].selected;
    button.disabled = view.busy;
  });
}

function renderField(id: string, value: string, busy: boolean): void {
  const input = element<HTMLInputElement>(id);
  // The field being typed in is ahead of the view; do not move its text under the user's hands.
  if (document.activeElement !== input && input.value !== value) input.value = value;
  input.disabled = busy;
}

export function render(view: View): void {
  element("template-missing").hidden = view.problems.template === null;
  element("game").hidden = view.problems.template !== null;
  say("template-problem", view.problems.template);

  renderOptions(view);
  say("options-problem", view.problems.options);

  renderField("folder", view.folder, view.busy);
  renderField("name", view.name, view.busy);
  say("folder-problem", view.problems.folder);
  say("name-problem", view.problems.name);
  say("game-name", view.game_name === null ? null : `The game will be called “${view.game_name}”.`);
  document.querySelectorAll<HTMLButtonElement>("button[data-idle-only]").forEach((button) => {
    button.disabled = view.busy;
  });

  element<HTMLButtonElement>("create").disabled = !view.can_create;
  element("create-problem").textContent = view.problems.create ?? "";
  element("created-folder").textContent = view.created?.folder ?? "";
  element("created-choices").replaceChildren(
    ...(view.created?.choices ?? []).map((title) => {
      const item = document.createElement("li");
      item.textContent = title;
      return item;
    }),
  );
  // Last, with their text in place, so that the whole of them is scrolled into view.
  // "busy" is about creating; a build or game shows its own state below.
  reveal("busy", view.busy && view.task?.status !== "running");
  reveal("created", view.created !== null);
  reveal("create-problem", view.problems.create !== null);
  renderPlay(view);
}

export function showFailure(message: string | null): void {
  say("failure", message);
}

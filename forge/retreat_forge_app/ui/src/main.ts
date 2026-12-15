// Every interaction is a command line: a click or a choice sends its `data-command`, typing sends
// its `data-input` command with the text. `window.__forge.command(line)` is the same path for
// scripts.

import { send } from "./host.js";
import { render, showFailure } from "./render.js";
import type { Response } from "./view.js";

declare global {
  interface Window {
    __forge?: { command(line: string): Promise<Response> };
  }
}

/** How often the screen is asked again while a job runs. */
const BUSY_POLL_MS = 200;

// Commands are answered in the order sent, so an older answer never overwrites a newer screen.
let queue: Promise<unknown> = Promise.resolve();
let poll: number | undefined;

function command(line: string): Promise<Response> {
  const answered = queue.then(async () => {
    const response = await send(line);
    render(response.view);
    window.clearTimeout(poll);
    if (response.view.busy) poll = window.setTimeout(() => void act("view.get"), BUSY_POLL_MS);
    return response;
  });
  queue = answered.catch(() => undefined);
  return answered;
}

/** A command the user caused: a refusal is shown at the top of the screen. */
async function act(line: string): Promise<void> {
  try {
    const response = await command(line);
    if (line !== "view.get") showFailure(response.error);
  } catch (error) {
    showFailure(String(error));
  }
}

document.addEventListener("click", (event) => {
  // A disabled button does not send clicks.
  const target = (event.target as Element).closest<HTMLElement>("button[data-command], input[data-command]");
  if (target?.dataset.command) void act(target.dataset.command);
});

document.addEventListener("input", (event) => {
  const field = event.target as HTMLInputElement;
  if (field.dataset.input) void act(`${field.dataset.input} ${field.value}`);
});

window.__forge = { command };
void act("view.get");

// Where command lines go: the Forge window (retreat_forge_app defines `__forgeHost`), or the check harness in a plain
// browser (scripts/window/check_cpp.mjs), which forwards them to the same backend.

import type { Response } from "./view.js";

declare global {
  interface Window {
    __forgeHost?: { dispatch(line: string): Promise<Response> };
    /** Given by the check harness: sends `{id, line}` as JSON. */
    __forgeBridge?: (message: string) => void;
    /** Called by the check harness with the answer to message `id`. */
    __forgeReply?: (id: number, response: Response) => void;
  }
}

const waiting = new Map<number, (response: Response) => void>();
let sent = 0;

window.__forgeReply = (id, response) => {
  waiting.get(id)?.(response);
  waiting.delete(id);
};

export function send(line: string): Promise<Response> {
  if (window.__forgeHost) return window.__forgeHost.dispatch(line);
  const bridge = window.__forgeBridge;
  if (!bridge) {
    return Promise.reject(new Error("this page works only inside Forge: start the retreat_forge_app program"));
  }
  return new Promise((resolve) => {
    sent += 1;
    waiting.set(sent, resolve);
    bridge(JSON.stringify({ id: sent, line }));
  });
}

// Small helpers for the parts of the screen declared in index.html.

export function element<T extends HTMLElement>(id: string): T {
  const found = document.getElementById(id);
  if (!found) throw new Error(`index.html lacks #${id}`);
  return found as T;
}

/** Shows or hides an element; one that appears is scrolled into view. */
export function reveal(id: string, shown: boolean): void {
  const target = element(id);
  const appears = target.hidden && shown;
  target.hidden = !shown;
  if (appears) target.scrollIntoView({ block: "nearest" });
}

/** Shows `text` in the element, or hides it when there is none. */
export function say(id: string, text: string | null): void {
  const target = element(id);
  target.hidden = text === null;
  target.textContent = text ?? "";
}

/** Fills a list with one item per text. */
export function list(id: string, texts: string[]): void {
  element(id).replaceChildren(
    ...texts.map((text) => {
      const item = document.createElement("li");
      item.textContent = text;
      return item;
    }),
  );
}

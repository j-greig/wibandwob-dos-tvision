import { WALKS } from "./walks.js";

document.querySelector("#walks").replaceChildren(...WALKS.map((w) => {
  const li = document.createElement("li");
  const name = document.createElement("h2");
  name.textContent = w.name;
  const when = document.createElement("p");
  when.textContent = `${w.day}, ${w.start}`;
  const what = document.createElement("p");
  what.textContent = `${w.miles} miles, ${w.lead}. ${w.places} places.`;
  li.append(name, when, what);
  return li;
}));

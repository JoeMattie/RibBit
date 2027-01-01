import { createEngine } from "./engine.js";
import { saveProject, loadProject, openProject, downloadProject } from "./projects.js";

const byId = id => document.getElementById(id);
const name = byId("name");
const tempo = byId("tempo");
const pitch = byId("pitch");
const velocity = byId("velocity");
const play = byId("play");
const grid = byId("grid");
const status = byId("status");
const file = byId("file");

let project = { version: 1, name: "Untitled", bpm: 120, tracks: 4, steps: 16, notes: [] };
let saved = project;
let selected;
let playing = false;
const cells = [];
const engine = createEngine(showStep, playbackError);

function showStep(step) {
  grid.querySelector(".current")?.classList.remove("current");
  if (!playing) return;
  grid.children[step].classList.add("current");
  byId("position").textContent = `Step ${step + 1} / 16`;
}

function stop() {
  playing = false;
  engine.stop();
  showStep();
  play.textContent = "Play";
  play.dataset.stopped = "";
  byId("position").textContent = "Stopped";
}

function playbackError(error) {
  stop();
  status.textContent = error.message;
}

play.onclick = async () => {
  if (playing) return stop();
  status.textContent = "";
  playing = true;
  play.textContent = "Stop";
  delete play.dataset.stopped;
  byId("position").textContent = "Starting";
  try {
    await engine.play(project);
  } catch (error) {
    playbackError(error);
  }
};

function change(fields) {
  project = { ...project, ...fields };
  status.textContent = "";
  if (playing) {
    try {
      engine.update(project);
    } catch (error) {
      playbackError(error);
    }
  }
}

tempo.oninput = () => {
  if (tempo.validity.valid) change({ bpm: tempo.valueAsNumber });
};
tempo.onblur = () => { tempo.value = project.bpm; };
name.oninput = () => change({ name: name.value });

function noteName(value) {
  const labels = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
  return labels[value % 12] + (Math.floor(value / 12) - 1);
}

for (let i = 36; i <= 84; i++) pitch.add(new Option(noteName(i), i));

function noteAt({ track, step }) {
  return project.notes.find(note => note.track === track && note.step === step);
}

function describe({ track, step }) {
  return `Track ${track + 1} · Step ${step + 1}`;
}

function draw(cell) {
  const note = noteAt(cell);
  const button = cell.button;
  button.textContent = note ? noteName(note.pitch) : "";
  button.setAttribute("aria-pressed", Boolean(note));
  const detail = note ? `${button.textContent}, velocity ${note.velocity}` : "empty";
  button.setAttribute("aria-label", `${describe(cell)}, ${detail}`);
  button.style.setProperty("--level", note ? note.velocity / 127 : 0);
}

function select(cell) {
  if (selected) selected.button.tabIndex = -1;
  selected = cell;
  cell.button.tabIndex = 0;
  const note = noteAt(cell);
  byId("selection").textContent = describe(cell);
  pitch.value = note?.pitch ?? 60;
  velocity.value = note?.velocity ?? 100;
  byId("level").textContent = velocity.value;
  pitch.disabled = velocity.disabled = byId("remove").disabled = !note;
}

function edit(remove = false) {
  const { track, step } = selected;
  const old = noteAt(selected);
  const notes = project.notes.filter(note => note !== old);
  if (!remove) notes.push({ track, step, pitch: Number(pitch.value), velocity: Number(velocity.value) });
  change({ notes });
  draw(selected);
  select(selected);
}

pitch.onchange = () => edit();
velocity.oninput = () => edit();
byId("remove").onclick = () => {
  edit(true);
  selected.button.focus();
};

function navigate(event, cell) {
  const { track, step } = cell;
  const moves = {
    ArrowLeft: [track, Math.max(0, step - 1)],
    ArrowRight: [track, Math.min(project.steps - 1, step + 1)],
    ArrowUp: [Math.max(0, track - 1), step],
    ArrowDown: [Math.min(project.tracks - 1, track + 1), step],
  };
  if (event.key === "Delete" || event.key === "Backspace") {
    event.preventDefault();
    if (noteAt(cell)) edit(true);
  } else if (moves[event.key]) {
    event.preventDefault();
    const [row, column] = moves[event.key];
    cells[column * project.tracks + row].button.focus();
  }
}

for (let step = 0; step < project.steps; step++) {
  const column = document.createElement("div");
  column.textContent = step + 1;
  for (let track = 0; track < project.tracks; track++) {
    const button = document.createElement("button");
    button.tabIndex = -1;
    const cell = { track, step, button };
    cells.push(cell);
    button.onfocus = () => select(cell);
    button.onclick = () => {
      select(cell);
      if (!noteAt(cell)) edit();
    };
    button.onkeydown = event => navigate(event, cell);
    column.append(button);
  }
  grid.append(column);
}

function display(next) {
  saved = next;
  project = next;
  name.value = project.name;
  tempo.value = project.bpm;
  cells.forEach(draw);
  select(cells[0]);
}

async function projectAction(action) {
  const buttons = byId("files").querySelectorAll("button");
  buttons.forEach(button => { button.disabled = true; });
  try {
    await action();
  } catch (error) {
    status.textContent = error.message;
  } finally {
    buttons.forEach(button => { button.disabled = false; });
  }
}

function replaceProject(next) {
  if (!next) {
    status.textContent = "No project saved in this browser.";
    return;
  }
  if (project !== saved && !confirm("Discard unsaved edits and replace this project?")) return;
  if (playing) stop();
  display(next);
  status.textContent = "Project opened.";
}

byId("save").onclick = () => projectAction(async () => {
  const snapshot = project;
  await saveProject(snapshot);
  saved = snapshot;
  status.textContent = saved === project ? "Saved in this browser." : "Newer edits are unsaved.";
});
byId("load").onclick = () => projectAction(async () => replaceProject(await loadProject()));
byId("download").onclick = () => projectAction(async () => {
  await downloadProject(project);
  status.textContent = "Download requested.";
});
byId("open").onclick = () => file.click();
file.onchange = () => {
  const source = file.files[0];
  file.value = "";
  if (source) projectAction(async () => replaceProject(await openProject(source)));
};

display(project);

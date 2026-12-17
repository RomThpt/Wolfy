"use strict";

const byId = id => document.getElementById(id);
const canvas = byId("canvas"), screenCanvas = byId("screen");
const animation = byId("animation"), key = byId("key");
const tools = ["pencil", "erase", "fill", "pick"];
const undo = [], redo = [], art = [], timeline = [], swatches = [];
const device = new Preview.Device();
let draft, theme, initialColors, library = new Map(), dirty = false;
let selected = 0, tool = "pencil", cursor = { x: 0, y: 0 }, stroke;
let step = 0, timer, deviceTimer, transfer, storageAvailable = true;

function message(text, error = false) {
  byId("status").textContent = text;
  byId("status").classList.toggle("error", error);
}

function busy(locked) {
  byId("workspace").disabled = locked;
  byId("download").disabled = !theme;
  byId("usb").disabled = !theme || !navigator.serial;
  byId("save").disabled = !theme || !storageAvailable;
  byId("undo").disabled = !undo.length;
  byId("redo").disabled = !redo.length;
}

function download(data, name) {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(data);
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 10000);
}

async function png(file, { name, width, height }) {
  const header = new DataView(await file.slice(0, 24).arrayBuffer());
  if (header.byteLength < 24 || header.getUint32(0) !== 0x89504e47 ||
      header.getUint32(4) !== 0x0d0a1a0a || header.getUint32(12) !== 0x49484452 ||
      header.getUint32(16) !== width || header.getUint32(20) !== height) {
    throw new Error(`${name} must be a ${width} × ${height} PNG.`);
  }
  const image = await createImageBitmap(file).catch(() => {
    throw new Error(`Cannot decode ${name}. Export it again as PNG.`);
  });
  try {
    if (image.width !== width || image.height !== height) throw new Error(`Check orientation of ${name}.`);
    const canvas = document.createElement("canvas");
    canvas.width = width;
    canvas.height = height;
    const context = canvas.getContext("2d");
    context.drawImage(image, 0, 0);
    return context.getImageData(0, 0, width, height);
  } finally {
    image.close();
  }
}

async function pack(files) {
  if (files.length === 1 && /\.wfy$/i.test(files[0].name)) {
    if (files[0].size !== Theme.length) throw new Error("Expected a 52,324-byte .wfy file.");
    return Theme.decode(new Uint8Array(await files[0].arrayBuffer()));
  }
  const [json, ...images] = ["theme.json", "sprites.png", "icons.png"].map(name => {
    const matches = files.filter(f => f.name === name &&
      (!f.webkitRelativePath || f.webkitRelativePath.split("/").length === 2));
    if (matches.length !== 1) throw new Error(`Select exactly one ${name} at the top level.`);
    return matches[0];
  });
  const metadata = JSON.parse(await json.text());
  const sheets = await Promise.all(images.map((file, i) => png(file, Theme.sheets[i])));
  return Theme.encode(metadata, ...sheets);
}

function sequence() { return draft.sequences[animation.selectedIndex]; }
function side() { return selected < 16 ? 80 : 16; }

function showStep() {
  const index = sequence()[step];
  timeline.forEach(({ button }, i) => button.classList.toggle("active", i === step));
  byId("info").textContent = "Step " + (step + 1) + " · Frame " + index;
  if (theme) Preview.render(screenCanvas.getContext("2d"), device, theme, index, art);
  if (byId("view").textContent !== device.description) byId("view").textContent = device.description;
  screenCanvas.setAttribute("aria-label", "Wolfy preview · " + device.description);
}

function syncDeviceTimer() {
  const active = timer && device.tickMs;
  if (!active && deviceTimer) {
    clearInterval(deviceTimer);
    deviceTimer = null;
  } else if (active && !deviceTimer) {
    deviceTimer = setInterval(() => {
      if (document.hidden || !theme) return;
      device.tick();
      showStep();
      if (!device.tickMs) syncDeviceTimer();
    }, device.tickMs);
  }
}

function play(active) {
  clearInterval(timer);
  timer = active ? setInterval(() => {
    if (document.hidden) return;
    step = (step + 1) % 4;
    showStep();
  }, 300) : null;
  syncDeviceTimer();
  byId("play").textContent = active ? "Pause" : "Play";
}

function drawCanvas() {
  const ctx = canvas.getContext("2d"), scale = canvas.width / side();
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  ctx.imageSmoothingEnabled = false;
  ctx.drawImage(art[selected], 0, 0, canvas.width, canvas.height);
  if (canvas.matches(":focus-visible")) {
    ctx.strokeStyle = "black";
    ctx.lineWidth = 3;
    ctx.strokeRect(cursor.x * scale, cursor.y * scale, scale, scale);
    ctx.strokeStyle = "white";
    ctx.lineWidth = 1;
    ctx.strokeRect(cursor.x * scale, cursor.y * scale, scale, scale);
  }
  byId("coords").textContent = "X " + cursor.x + " · Y " + cursor.y;
}

function drawTile(n) {
  const data = draft.tiles[n], image = new ImageData(art[n].width, art[n].height);
  const palette = theme?.palette || Studio.palette(draft);
  data.forEach((value, i) => {
    if (value) {
      image.data.set(palette[value - 1], i * 4);
      image.data[i * 4 + 3] = 255;
    }
  });
  art[n].getContext("2d").putImageData(image, 0, 0);
}

function showTimeline() {
  timeline.forEach(({ thumbnail, input }, i) => {
    const n = sequence()[i];
    input.selectedIndex = n;
    const ctx = thumbnail.getContext("2d");
    ctx.clearRect(0, 0, 80, 80);
    ctx.drawImage(art[n], 0, 0);
  });
  showStep();
}

function selectTile(n) {
  if (selected !== n) cursor = { x: 0, y: 0 };
  selected = n;
  byId("title").textContent = art[n].parentElement.title;
  byId("dimensions").textContent = side() + " × " + side();
  art.forEach((tile, i) => tile.parentElement.setAttribute("aria-pressed", i === n));
  drawCanvas();
}

function selectInk(i) {
  key.selectedIndex = i;
  byId("color").value = draft.colors[i];
  swatches.forEach((button, n) => {
    button.style.backgroundColor = draft.colors[n];
    button.setAttribute("aria-pressed", i === n);
  });
}

function selectTool(name) {
  tool = name;
  tools.forEach(id => byId(id).setAttribute("aria-pressed", name === id));
}

function render() {
  try {
    theme = Studio.pack(draft);
    byId("validation").textContent = "";
    message(dirty ? "Unsaved edits" : theme.name + " · WFY1 · 52,324 bytes");
  } catch (error) {
    theme = null;
    byId("validation").textContent = error.message + " Device preview paused.";
    message("");
  }
  byId("name").value = draft.name;
  if (theme) {
    [...theme.frames, ...theme.glyphs].forEach((data, i) => {
      art[i].getContext("2d").putImageData(new ImageData(data, art[i].width), 0, 0);
    });
  } else art.forEach((_, i) => drawTile(i));
  selectInk(key.selectedIndex);
  selectTile(selected);
  showTimeline();
  busy(false);
}

function remember(previous) {
  undo.push(previous);
  if (undo.length > 40) undo.shift();
  redo.length = 0;
  dirty = true;
  render();
}

function change(edit) {
  const previous = structuredClone(draft);
  edit();
  remember(previous);
}

function historyMove(from, to) {
  to.push(draft);
  draft = from.pop();
  dirty = true;
  render();
}

function load(value) {
  if (dirty && !confirm("Discard unsaved edits and open " + value.name + "?")) return;
  draft = Studio.unpack(value);
  initialColors = draft.colors.slice();
  dirty = false;
  undo.length = redo.length = 0;
  animation.selectedIndex = selected = step = 0;
  key.value = "accent";
  device.press("back");
  device.tool = 0;
  selectTool("pencil");
  render();
  play(!matchMedia("(prefers-reduced-motion: reduce)").matches);
}

function point(event, target) {
  const rect = target.getBoundingClientRect();
  const width = target === canvas ? side() : target.width;
  const height = target === canvas ? side() : target.height;
  return { x: Math.floor((event.clientX - rect.left) * width / rect.width),
    y: Math.floor((event.clientY - rect.top) * height / rect.height) };
}

function paint(to) {
  const tile = draft.tiles[selected], offset = to.y * side() + to.x;
  const ink = tool === "erase" ? 0 : key.selectedIndex + 1;
  if (tool === "pick") {
    if (tile[offset]) selectInk(tile[offset] - 1);
    selectTool(tile[offset] ? "pencil" : "erase");
  } else if (tool === "fill") Studio.fill(tile, offset, ink);
  else Studio.line(tile, stroke?.last || to, to, ink);
  cursor = to;
  drawTile(selected);
  drawCanvas();
}

canvas.onpointerdown = event => {
  if (stroke || touch || event.button || byId("workspace").disabled) return;
  const to = point(event, canvas);
  if (to.x < 0 || to.y < 0 || to.x >= side() || to.y >= side()) return;
  if (tool === "pick") return paint(to);
  if (tool === "fill") return change(() => paint(to));
  canvas.setPointerCapture(event.pointerId);
  busy(true);
  stroke = { id: event.pointerId, previous: structuredClone(draft), last: to };
  paint(to);
};
canvas.onpointermove = event => {
  if (stroke?.id !== event.pointerId) return;
  const to = point(event, canvas);
  if (to.x < 0 || to.y < 0 || to.x >= side() || to.y >= side()) {
    stroke.last = null;
    return;
  }
  paint(to);
  stroke.last = to;
};
canvas.onpointerup = event => {
  if (stroke?.id !== event.pointerId) return;
  canvas.onpointermove(event);
  const previous = stroke.previous;
  stroke = null;
  remember(previous);
};
canvas.onlostpointercapture = canvas.onpointercancel = event => {
  if (stroke?.id !== event.pointerId) return;
  draft = stroke.previous;
  stroke = null;
  render();
};
canvas.onfocus = canvas.onblur = drawCanvas;
canvas.onkeydown = event => {
  if (stroke || byId("workspace").disabled) return;
  const moves = { ArrowUp: [0, -1], ArrowDown: [0, 1], ArrowLeft: [-1, 0], ArrowRight: [1, 0] };
  if (event.key === " ") {
    event.preventDefault();
    if (tool === "pick") paint(cursor);
    else change(() => paint(cursor));
  } else if (moves[event.key]) {
    event.preventDefault();
    const [dx, dy] = moves[event.key];
    const clamp = n => Math.max(0, Math.min(n, side() - 1));
    cursor = { x: clamp(cursor.x + dx), y: clamp(cursor.y + dy) };
    drawCanvas();
  }
};

function press(action, origin) {
  if (byId("workspace").disabled || !theme) return;
  const pose = device.press(action, origin);
  syncDeviceTimer();
  if (pose) {
    animation.value = pose;
    step = 0;
    showTimeline();
  } else showStep();
}
for (const id of ["next", "back"]) byId(id).onclick = () => press(id);
let selectOrigin;
byId("select").onpointerdown = () => { selectOrigin = device.state; };
byId("select").onkeydown = event => {
  if (event.key !== " " && event.key !== "Enter") return;
  if (event.repeat) event.preventDefault();
  else selectOrigin = device.state;
};
byId("select").onclick = () => {
  press("select", selectOrigin);
  selectOrigin = undefined;
};

function target(event) {
  const { x, y } = point(event, screenCanvas);
  return device.hit(x, y);
}
let touch;
screenCanvas.onpointerdown = event => {
  if (event.button || touch || byId("workspace").disabled) return;
  screenCanvas.setPointerCapture(event.pointerId);
  touch = { id: event.pointerId, action: target(event), origin: device.state };
};
screenCanvas.onpointermove = event => {
  if (touch?.id === event.pointerId && target(event) !== touch.action) touch = null;
};
screenCanvas.onpointerup = event => {
  if (touch?.id !== event.pointerId) return;
  const { action, origin } = touch;
  touch = null;
  if (action !== undefined && action === target(event)) press(action, origin);
};
screenCanvas.onlostpointercapture = screenCanvas.onpointercancel = () => { touch = null; };

function thumbnail(parent, title, size, click) {
  const button = document.createElement("button"), image = document.createElement("canvas");
  button.title = title;
  button.setAttribute("aria-label", title);
  button.onclick = click;
  image.width = image.height = size;
  button.append(image);
  parent.append(button);
  return image;
}

for (let i = 0; i < 24; ++i) {
  const sprite = i < 16;
  const image = thumbnail(byId(sprite ? "frames" : "icons"),
    sprite ? "Frame " + i : Theme.icons[i - 16] + " icon", sprite ? 80 : 16, () => selectTile(i));
  if (sprite) {
    const label = document.createElement("span");
    label.textContent = i;
    image.parentElement.append(label);
  }
  art.push(image);
}
for (const name of Theme.animations) animation.add(new Option(name));
for (let i = 0; i < 4; i++) {
  const slot = document.createElement("div"), input = document.createElement("select");
  const image = thumbnail(slot, "Edit step " + (i + 1), 80, () => {
    play(false);
    step = i;
    selectTile(sequence()[i]);
    showStep();
  });
  input.setAttribute("aria-label", "Frame at step " + (i + 1));
  for (let j = 0; j < 16; j++) input.add(new Option(j));
  input.onchange = () => {
    play(false);
    step = i;
    change(() => { sequence()[i] = input.selectedIndex; });
  };
  slot.append(input);
  byId("timeline").append(slot);
  timeline.push({ button: image.parentElement, thumbnail: image, input });
}
animation.onchange = () => { step = 0; showTimeline(); };
byId("play").onclick = () => play(!timer);
byId("step").onclick = () => {
  play(false);
  if (theme) device.tick();
  step = (step + 1) % 4;
  showStep();
};

Theme.colors.forEach((name, i) => {
  key.add(new Option(name));
  const button = document.createElement("button");
  button.title = name;
  button.setAttribute("aria-label", "Paint with " + name);
  button.onclick = () => { selectInk(i); selectTool("pencil"); };
  swatches.push(button);
  byId("palette").append(button);
});
key.onchange = () => selectInk(key.selectedIndex);
byId("color").onchange = event => change(() => { draft.colors[key.selectedIndex] = event.target.value; });
byId("reset").onclick = () => change(() => { draft.colors = initialColors.slice(); });
byId("name").oninput = event => change(() => { draft.name = event.target.value; });
for (const id of tools) byId(id).onclick = () => selectTool(id);
byId("undo").onclick = () => historyMove(undo, redo);
byId("redo").onclick = () => historyMove(redo, undo);

const librarySelect = byId("library");
function refreshLibrary() {
  librarySelect.replaceChildren(new Option("Evergreen · built-in", ""));
  for (const name of library.keys()) librarySelect.add(new Option(name, name));
  byId("remove").disabled = !librarySelect.value;
  byId("backup").disabled = !library.size;
  byId("restore").disabled = !storageAvailable;
}
function persist(next, selectedName = "") {
  try {
    localStorage.setItem(Studio.storageKey, Studio.backup(next));
  } catch {
    message("Cannot save library. Check browser storage or download the theme.", true);
    return false;
  }
  library = next;
  refreshLibrary();
  librarySelect.value = selectedName;
  byId("remove").disabled = !selectedName;
  return true;
}
try {
  const saved = localStorage.getItem(Studio.storageKey);
  if (saved) library = Studio.restore(saved);
} catch {
  storageAvailable = false;
  byId("storage").textContent = "Library unavailable. Existing storage untouched. Use .wfy downloads.";
}
refreshLibrary();
librarySelect.onchange = () => { byId("remove").disabled = !librarySelect.value; };
byId("save").onclick = () => {
  if (library.has(theme.name) && !confirm("Replace saved theme " + theme.name + "?")) return;
  if (persist(new Map(library).set(theme.name, theme.bytes), theme.name)) {
    dirty = false;
    message("Saved " + theme.name + " in this browser.");
  }
};
byId("remove").onclick = () => {
  const name = librarySelect.value;
  if (!name || !confirm("Delete " + name + " from this browser?")) return;
  const next = new Map(library);
  next.delete(name);
  if (persist(next)) message("Deleted " + name + " from library.");
};
byId("backup").onclick = () => download(
  new Blob([Studio.backup(library)], { type: "application/json" }), "wolfy-library.json");

async function run(action) {
  busy(true);
  try {
    await action();
  } catch (error) {
    message(error instanceof SyntaxError ? "Invalid JSON. Check your file." : error.message, true);
  } finally {
    busy(false);
  }
}
function pickFiles(inputId, buttonId, action) {
  const input = byId(inputId);
  byId(buttonId).onclick = () => input.click();
  input.onchange = () => {
    const files = Array.from(input.files);
    input.value = "";
    if (files.length) run(() => action(files));
  };
}
pickFiles("archive", "restore", async ([file]) => {
  const next = Studio.restore(await file.text());
  if (!confirm("Replace the saved library with " + next.size + " themes? The editor stays open.")) return;
  if (persist(next)) message("Restored " + library.size + " themes.");
});
for (const name of ["Folder", "Files"]) {
  pickFiles(name.toLowerCase(), "choose" + name, async files => load(await pack(files)));
}
if (!("webkitdirectory" in byId("folder"))) byId("chooseFolder").hidden = true;
pickFiles("tile", "import", async ([file]) => {
  const image = await png(file, { name: file.name, width: side(), height: side() });
  const palette = theme?.palette || Studio.palette(draft);
  change(() => {
    const tile = draft.tiles[selected];
    for (let i = 0; i < tile.length; i++) tile[i] = Theme.closest(image.data, i * 4, palette);
  });
});
byId("export").onclick = () => {
  const name = byId("title").textContent + ".png";
  art[selected].toBlob(blob => blob ? download(blob, name) : message("Cannot export PNG.", true));
};
byId("download").onclick = () => {
  download(new Blob([theme.bytes], { type: "application/octet-stream" }),
    theme.name.replace(/[^a-z0-9_-]+/gi, "-") + ".wfy");
};

if (!navigator.serial) byId("usbHelp").textContent =
  "USB requires Web Serial. Try desktop Chrome or Edge, or use Wi-Fi.";
byId("cancel").onclick = () => transfer.abort();
byId("usb").onclick = () => run(async () => {
  const progress = byId("progress");
  try {
    const port = await navigator.serial.requestPort();
    transfer = new AbortController();
    progress.max = theme.bytes.length;
    progress.value = 0;
    progress.hidden = byId("cancel").hidden = false;
    message("Sending theme… Keep USB connected.");
    await uploadTheme(port, theme.bytes, sent => { progress.value = sent; }, 5000, transfer.signal);
    message("Wolfy accepted the theme.");
  } catch (error) {
    if (error.name === "NotFoundError") message("No port selected.");
    else if (error.name === "AbortError") message("Transfer cancelled. Check the active theme on Wolfy.");
    else message(error.message + " Check the active theme and reopen the USB installer.", true);
  } finally {
    progress.hidden = byId("cancel").hidden = true;
    transfer = null;
  }
});

let settingsFile;
if (!navigator.serial) {
  byId("configHelp").textContent = "Settings transfers require Web Serial. Try desktop Chrome or Edge.";
  byId("settingsFile").disabled = byId("settingsBackup").disabled = true;
}
byId("settingsFile").onchange = () => run(async () => {
  const file = byId("settingsFile").files[0];
  settingsFile = undefined;
  byId("settingsRestore").disabled = true;
  if (!file) return;
  if (file.size !== Config.size) throw new Error("Choose a 49-byte .wfs file.");
  settingsFile = Config.check(new Uint8Array(await file.arrayBuffer()));
  byId("settingsRestore").disabled = false;
  message("Settings checked. Choose Restore settings to send the file for confirmation.");
});

function settingsUsb(backup) {
  return run(async () => {
    const port = await navigator.serial.requestPort();
    transfer = new AbortController();
    byId("cancel").hidden = false;
    message("Checking settings over USB…");
    try {
      const bytes = await Config.transfer(port, backup, transfer.signal);
      if (backup) message("Choose Confirm on Wolfy to apply the settings, or Cancel to keep yours.");
      else {
        download(new Blob([bytes], { type: "application/octet-stream" }), "wolfy-settings.wfs");
        message("Downloaded settings backup.");
      }
    } catch (error) {
      message(error.message + " Cancel on Wolfy before retrying.", true);
    } finally {
      byId("cancel").hidden = true;
      transfer = null;
    }
  });
}
byId("settingsBackup").onclick = () => settingsUsb();
byId("settingsRestore").onclick = () => settingsUsb(settingsFile);

const builtIn = Object.entries(evergreen).map(([name, data]) =>
  new File([Studio.fromBase64(data)], name, { type: name.endsWith(".png") ? "image/png" : "application/json" }));
byId("open").onclick = () => run(async () => {
  const bytes = library.get(librarySelect.value);
  load(bytes ? Theme.decode(bytes) : await pack(builtIn));
});
byId("open").onclick();

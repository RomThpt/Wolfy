"use strict";

const byId = id => document.getElementById(id);
const display = document.querySelector(".screen canvas");
const ctx = display.getContext("2d");
const swatches = byId("palette").getContext("2d");
const animation = byId("animation");
const key = byId("key");
const color = byId("color");
let original, edits, theme, frame = 0, timer;
let valid = false;

function busy(locked) {
  byId("chooseFolder").disabled = byId("chooseFiles").disabled = locked;
  byId("download").disabled = locked || !valid;
  byId("usb").disabled = locked || !valid || !navigator.serial;
  key.disabled = color.disabled = byId("reset").disabled = locked;
  byId("editor").hidden = !theme;
  animation.disabled = byId("play").disabled = byId("step").disabled = !theme;
}

function message(id, text, error = false) {
  byId(id).textContent = text;
  byId(id).classList.toggle("error", error);
}

function rgb(index) {
  return theme ? `rgb(${theme.palette[index].join(",")})` : "#e2eae4";
}

function palette() {
  for (let i = 0; i < Theme.colors.length; ++i) {
    swatches.fillStyle = rgb(i);
    swatches.fillRect(i * 30 + 1, 0, 28, 36);
  }
}

// Draw with source-over compositing so transparent pixels reveal the theme background.
function tile(data, size, x, y) {
  const sprite = document.createElement("canvas");
  sprite.width = sprite.height = size;
  sprite.getContext("2d").putImageData(new ImageData(data, size), 0, 0);
  ctx.drawImage(sprite, x, y);
}

function draw() {
  const index = theme.sequences[animation.selectedIndex][frame];
  ctx.fillStyle = rgb(0);
  ctx.fillRect(0, 0, 240, 135);
  ctx.fillStyle = rgb(4);
  ctx.textAlign = "center";
  ctx.font = "bold 10px monospace";
  ctx.fillText(theme.name, 120, 14);
  tile(theme.frames[index], 80, 80, 19);
  theme.glyphs.forEach((data, i) => {
    ctx.fillStyle = rgb(i === 0 ? 2 : 1);
    ctx.fillRect(10 + i * 28, 104, 24, 24);
    ctx.strokeStyle = rgb(i === 0 ? 3 : 6);
    ctx.strokeRect(10.5 + i * 28, 104.5, 23, 23);
    tile(data, 16, 14 + i * 28, 108);
  });
  byId("info").textContent = `${animation.value} · Step ${frame + 1} of 4 · Frame ${index}`;
}

function next() {
  frame = (frame + 1) % 4;
  draw();
}

function play(active) {
  clearInterval(timer);
  timer = active ? setInterval(next, 300) : null;
  byId("play").textContent = active ? "Pause" : "Play";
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

function resetPalette() {
  edits = original.palette.map(rgb => "#" + rgb.map(c => c.toString(16).padStart(2, "0")).join(""));
  color.value = edits[key.selectedIndex];
}

function updatePalette() {
  message("transfer", "");
  try {
    theme = Theme.recolor(original, edits);
    valid = true;
    palette();
    draw();
    message("validation", "");
  } catch (error) {
    valid = false;
    message("validation", error.message + " Showing the last valid preview.", true);
  }
  busy(false);
}

async function load(files) {
  play(false);
  theme = null;
  valid = false;
  busy(true);
  message("validation", "");
  message("transfer", "");
  message("status", "Checking files…");
  try {
    theme = original = await pack(files);
    key.value = "accent";
    resetPalette();
    frame = animation.selectedIndex = 0;
    draw();
    play(!matchMedia("(prefers-reduced-motion: reduce)").matches);
    valid = true;
    message("status", `${theme.name} · 52,324 bytes · Checksum verified`);
  } catch (error) {
    theme = null;
    message("status", error instanceof SyntaxError ? "Check the JSON syntax in theme.json." : error.message, true);
    byId("info").textContent = "Fix the files and select them again.";
  } finally {
    display.hidden = !theme;
    byId("landscape").toggleAttribute("hidden", !!theme);
    palette();
    busy(false);
  }
}

for (const key of ["Folder", "Files"]) {
  const input = byId(key.toLowerCase());
  byId("choose" + key).onclick = () => input.click();
  input.onchange = () => {
    if (input.files.length) load(Array.from(input.files));
    input.value = "";
  };
}
if (!("webkitdirectory" in byId("folder"))) byId("chooseFolder").hidden = true;
if (!navigator.serial) byId("usbHelp").textContent =
  "USB requires Web Serial. Try desktop Chrome or Edge, or use Wi-Fi.";
for (const name of Theme.animations) animation.add(new Option(name));
animation.onchange = () => {
  frame = 0;
  draw();
};
byId("play").onclick = () => play(!timer);
byId("step").onclick = () => {
  play(false);
  next();
};

for (const name of Theme.colors) key.add(new Option(name));
key.onchange = () => { color.value = edits[key.selectedIndex]; };
color.oninput = () => {
  edits[key.selectedIndex] = color.value;
  updatePalette();
};
byId("reset").onclick = () => {
  resetPalette();
  updatePalette();
};

byId("download").onclick = () => {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(new Blob([theme.bytes], { type: "application/octet-stream" }));
  link.download = (theme.name.replace(/[^a-z0-9_-]+/gi, "-") || "theme") + ".wfy";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 10000);
};

byId("usb").onclick = async () => {
  const progress = byId("progress");
  message("transfer", "");
  busy(true);
  try {
    const port = await navigator.serial.requestPort();
    progress.max = theme.bytes.length;
    progress.value = 0;
    progress.hidden = false;
    message("transfer", "Sending theme… Keep USB connected.");
    await uploadTheme(port, theme.bytes, sent => { progress.value = sent; });
    message("transfer", "Wolfy accepted the theme.");
  } catch (error) {
    if (error.name === "NotFoundError") message("transfer", "No port selected.");
    else message("transfer", error.message + " Reopen the USB install screen and retry.", true);
  } finally {
    progress.hidden = true;
    busy(false);
  }
};

palette();
busy(false);

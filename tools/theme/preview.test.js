"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const Preview = require("./preview");
const Studio = require("./studio");
const metadata = require("../../themes/Evergreen/theme.json");
const theme = { name: metadata.name, palette: Studio.palette({ colors: Object.values(metadata.colors) }),
  frames: Array.from({ length: 16 }, () => new Uint8ClampedArray(80 * 80 * 4).with(-1, 255)),
  sequences: Object.values(metadata.animations) };
const art = Array.from({ length: 24 }, (_, i) => i);

const names = ["Remote", "Level", "Battery", "Wolfy", "Ports", "Nearby", "Radios", "Themes",
  "System", "Focus", "Motion", "Games", "Scope", "Sensors", "Air Mouse", "Media", "Walkie",
  "Library", "Update", "Music", "FSK", "Home", "LoRaWAN", "LoRa Chat", "Mesh", "Radio Settings", "Radio Pair", "Meshtastic"];
const counts = [5, 2, 0, 3, 4, 3, 4, 3, 0, 5, 2, 3, 3, 3, 3, 4, 1, 4, 2, 11, 6, 3, 3, 1, 1, 5, 3, 8];
const groups = {
  Messages: ["Meshtastic", "LoRa Chat", "Mesh"],
  Radio: ["Radios", "Nearby", "FSK", "LoRaWAN"],
  Control: ["Remote", "Home", "Media", "Air Mouse"],
  Tools: ["Level", "Ports", "Sensors", "Scope", "Motion", "Focus"],
  Play: ["Music", "Games"],
  Settings: ["Device setup", "Battery", "Wolfy", "Themes", "System", "Library", "Update",
    "Radio Settings", "Radio Pair", "Developer"]
};

function gesture(d, ...points) {
  const [start, ...rest] = points.map(([x, y]) => ({ x, y }));
  const touch = new Preview.Touch(d, start);
  for (const point of rest) touch.move(point);
  d.press(touch.release(rest.at(-1) || start), touch.origin);
}

function choose(d, item, touch) {
  const i = d.labels.indexOf(item);
  assert.notEqual(i, -1, d.name + " missing " + item);
  if (touch) {
    for (let n = 0; n < i && i >= d.first + d.rects.length; n++)
      gesture(d, [120, 110], [120, 55]);
    const [x, y, w, h] = d.rects[i - d.first];
    gesture(d, [x + w - 1, y + h - 1]);
  } else {
    for (let n = 0; n < i; n++) d.press("next");
    assert.equal(d.focus, i);
    d.press("select");
  }
}

function openTool(d, name, touch = false, demo = name === "Walkie") {
  d.press("desktop");
  choose(d, "Menu", touch);
  assert.deepEqual(d.labels, Object.keys(groups));
  const target = demo ? "Developer" : name;
  const group = Object.keys(groups).find(key => groups[key].includes(target));
  choose(d, group, touch);
  assert.deepEqual(d.labels, groups[group]);
  choose(d, target, touch);
  if (demo) choose(d, name + " demo", touch);
  assert.equal(d.name, name);
  assert.equal(d.tickMs, 0);
  assert.equal(d.active, -1);
}

function render(device, selected = theme) {
  const labels = [], icons = [], outlines = [], bars = [], ears = [];
  const ctx = {
    beginPath() {}, fill() {},
    roundRect(x, y, w, h, radius) {
      assert.ok(x >= 0 && y >= 0 && x + w <= 240 && y + h <= 135);
      if (radius === 8 && this.fillStyle === Studio.hex(selected.palette[3]))
        outlines.push([x, y, w, h]);
      if (x >= 10 && x < 160 && w === 2 && y + h === 104)
        bars.push([x, h, this.fillStyle]);
      if (y === 46 && w === 1 && h === 1) ears.push([x, this.fillStyle]);
    },
    fillText(value, x, y, max) {
      assert.ok(typeof value === "string" && value.length && max > 0);
      assert.ok(x >= 0 && x < 240 && y >= 0 && y < 135);
      labels.push(value);
    },
    drawImage(tile, ...rect) {
      assert.ok(Number.isInteger(tile) && tile >= 0 && tile < 24);
      if (device.state.pulse) {
        const [x, y] = rect;
        assert.deepEqual(rect, [x, y, 1, 1, 119 + Math.floor(x / 2), 38 + Math.floor(y / 2), 1, 1]);
        assert.equal(selected.frames[tile][(y * 80 + x) * 4 + 3], 255);
      }
      icons.push(tile);
    }
  };
  Preview.render(ctx, device, selected, 15, art);
  const target = device.rects[device.focus - device.first];
  const outlined = !device.list && (device.name !== "Desktop" || device.focus === 3);
  assert.deepEqual(outlines, outlined && target ? [target] : []);
  if (device.list) {
    assert.ok(labels.includes(device.labels[device.focus]));
    assert.ok(labels.includes(">"));
  }
  return { labels, icons, bars, ears };
}

test("desktop and all six lists use the themed sprite and eight stable WFY1 icons", () => {
  const d = new Preview.Device();
  assert.equal(Preview.toolCount, names.length);
  assert.deepEqual(d.labels, ["Menu", "Favorites", "Wolfy", "Battery"]);
  for (let i = 0; i < 4; i++) {
    assert.equal(d.focus, i);
    const { labels, icons } = render(d);
    assert.deepEqual(icons, [15]);
    for (const text of ["Menu", "Favorites", "--:--", "UTC", "78%"]) assert.ok(labels.includes(text));
    d.press("next");
  }
  d.press("select");
  const drawn = new Set();
  for (const [group, entries] of Object.entries(groups)) {
    assert.equal(d.labels[d.focus], group);
    render(d);
    d.press("select");
    assert.deepEqual(d.labels, entries);
    for (let i = 0; i < entries.length; i++) {
      const first = Math.max(0, Math.min(i - 1, entries.length - 3));
      assert.equal(d.first, first);
      const visible = entries.slice(first, first + 3);
      const { labels, icons } = render(d);
      assert.deepEqual(labels.filter(label => entries.includes(label)), visible);
      assert.deepEqual(icons, visible.map(name => names.indexOf(name)).filter(id => id >= 0 && id < 8).map(id => 16 + id));
      icons.forEach(id => drawn.add(id));
      d.rects.forEach(([x, y, w, h], row) => {
        assert.equal(d.hit(x, y), first + row);
        assert.equal(d.hit(x + w - 1, y + h - 1), first + row);
        assert.equal(d.hit(x + w, y + h), undefined);
      });
      if (group === "Play") assert.equal(d.hit(90, 110), undefined);
      d.press("next");
    }
    assert.equal(d.focus, 0);
    d.press("back");
    d.press("next");
  }
  assert.deepEqual([...drawn].sort(), [16, 17, 18, 19, 20, 21, 22, 23]);
});

test("touch and keys reach each tool idle, preserve focus and clear examples on exit", () => {
  const d = new Preview.Device();
  for (const touch of [false, true]) for (const [tool, name] of names.entries()) {
    openTool(d, name, touch);
    assert.equal(d.tool, tool);
    assert.ok(d.open && d.description.startsWith(name));
    assert.equal(d.rects.length, counts[tool]);
    assert.equal(d.focus, tool === 0 ? 3 : 0);
    assert.deepEqual(d.state, {});
    render(d);
    const start = d.focus;
    for (let i = 0; i < d.rects.length; i++) {
      assert.equal(d.focus, (start + i) % counts[tool]);
      d.press("next");
    }
    assert.equal(d.focus, start);
    d.rects.forEach(([a, b, width, height], i) => {
      assert.equal(d.hit(a, b), i);
      assert.equal(d.hit(a + width - 1, b + height - 1), i);
      assert.notEqual(d.hit(a + width, b + height), i);
      d.press(d.hit(a, b));
      assert.equal(d.focus, i);
      render(d);
    });
    gesture(d, [47, 31]);
    assert.ok(!d.open && d.active === -1);
    assert.deepEqual(d.state, {});
    assert.equal(d.labels[d.focus], name === "Walkie" ? "Walkie demo" : name);
    d.press("back");
    if (name === "Walkie") d.press("back");
    assert.equal(d.name, "Menu");
    assert.ok(groups[d.labels[d.focus]].includes(name === "Walkie" ? "Developer" : name));
    d.press("back");
    assert.equal(d.description, "Desktop · Menu");
  }
});

test("touch gestures consume their release, clamp, cancel on reversal and respect stale targets", () => {
  const d = new Preview.Device();
  const held = d.state;
  gesture(d, [12, 118]);
  d.press("select", held);
  assert.equal(d.description, "Menu · Messages");
  gesture(d, [100, 50], [100, 82]);
  assert.equal(d.focus, 0);
  gesture(d, [100, 100], [100, 68]);
  assert.equal(d.focus, 1);
  gesture(d, [100, 100], [100, 55], [100, 69]);
  gesture(d, [100, 100], [125, 68]);
  gesture(d, [100, 78], [100, 112], [100, 78]);
  assert.equal(d.description, "Menu · Radio");
  for (let i = 0; i < 8; ++i) gesture(d, [120, 125], [120, 20]);
  assert.equal(d.description, "Menu · Settings");
  gesture(d, [110, 110]);
  gesture(d, [12, 48], [95, 48]);
  assert.equal(d.description, "Menu · Settings");
  gesture(d, [12, 48], [95, 48], [80, 48]);
  assert.equal(d.description, "Menu · Settings");
  gesture(d, [23, 10], [23, 55]);
  assert.equal(d.description, "Favorites · Battery");
  gesture(d, [16, 94], [76, 94]);
  assert.equal(d.description, "Favorites · Battery");
  gesture(d, [15, 94], [75, 94]);
  assert.equal(d.description, "Desktop · Menu");
  gesture(d, [210, 8]);
  assert.equal(d.name, "Battery");
  gesture(d, [16, 8]);
  assert.equal(d.description, "Desktop · Battery");
  gesture(d, [140, 50]);
  assert.equal(d.name, "Wolfy");
  d.press("back");
  assert.equal(d.description, "Desktop · Wolfy");
});

test("a partial or reversed Back swipe inside a large control cannot become a tap", () => {
  const d = new Preview.Device();
  openTool(d, "Remote");
  for (const path of [[[65, 52]], [[65, 52], [10, 52]], [[35, 52]], [[10, 77]], [[85, 52], [51, 52]]]) {
    gesture(d, [10, 52], ...path);
    assert.equal(d.focus, 3);
    assert.equal(d.active, -1);
  }
  gesture(d, [10, 52], [34, 52]);
  assert.equal(d.focus, 0);
  gesture(d, [10, 52], [70, 52]);
  assert.equal(d.description, "Control · Remote");
});

function controls(d) {
  function element() { return { setPointerCapture() {} }; }
  const events = { addEventListener(name, fn) { this[name] = fn; } };
  const ui = { next: element(), select: element(), back: element(), screen: element(),
    point: ({ x, y }) => ({ x, y }), workspace: {}, events };
  ui.input = Preview.bindControls(d, d.press.bind(d), ui);
  return ui;
}

test("pointer and keyboard holds consume the following release and click", t => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const d = new Preview.Device();
  const { next, select, events } = controls(d);
  const pointer = { button: 0, pointerId: 1 };
  function tap(button, duration) {
    button.onpointerdown(pointer);
    t.mock.timers.tick(duration);
    button.onpointerup(pointer);
    button.onlostpointercapture(pointer);
    button.onclick({ detail: 1 });
  }
  tap(next, 700);
  assert.equal(d.description, "Favorites · Battery");
  tap(select, 700);
  assert.equal(d.description, "Desktop · Menu");
  tap(select, 699);
  assert.equal(d.description, "Menu · Messages");
  const event = { key: "Enter", preventDefault() {} };
  select.onkeydown(event);
  t.mock.timers.tick(700);
  events.keyup(event);
  assert.equal(d.description, "Desktop · Menu");
  next.onpointerdown(pointer);
  next.onpointercancel(pointer);
  t.mock.timers.tick(700);
  assert.equal(d.description, "Desktop · Menu");
  select.onclick({ detail: 0 });
  assert.equal(d.description, "Menu · Messages");
});

test("overlapping inputs cancel both actions and all holds until the last release", t => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const d = new Preview.Device();
  d.press("favorites");
  d.press(4);
  const ui = controls(d);
  const key = { key: "Enter", preventDefault() {} };
  const first = { button: 0, pointerId: 1, x: 50, y: 51 };
  const second = { ...first, pointerId: 2, x: 151 };
  for (const [a, b] of [["select", "next"], ["next", "select"], ["select", "screen"],
    ["screen", "next"], ["screen", "screen"]]) {
    for (const reverse of [false, true]) for (const duration of [0, 800]) {
      ui[a].onpointerdown(first);
      ui[b].onpointerdown(second);
      t.mock.timers.tick(duration);
      ui[reverse ? b : a].onpointerup(reverse ? second : first);
      assert.ok(ui.input.active);
      ui.select.onkeydown(key);
      ui.events.keyup(key);
      ui[reverse ? a : b].onpointerup(reverse ? first : second);
      assert.equal(ui.input.active, false);
      assert.equal(d.description, "Setup · Muted");
      assert.ok(!d.sound && !d.dim);
    }
  }
  ui.select.onkeydown(key);
  ui.screen.onpointerdown(first);
  ui.select.onblur();
  ui.screen.onpointercancel(first);
  ui.screen.onpointerdown(second);
  ui.events.keyup(key);
  ui.screen.onpointerup(second);
  assert.equal(d.description, "Setup · Muted");
  assert.ok(!d.sound && !d.dim);
  ui.screen.onpointerdown(first);
  ui.screen.onpointerup(first);
  assert.ok(d.sound);
});

test("Favorites, setup, clock, pinning and sorting stay local to the preview", () => {
  const d = new Preview.Device();
  gesture(d, [116, 121]);
  assert.deepEqual(d.labels, ["Battery", "Radios", "Themes", "System", "Setup"]);
  render(d);
  for (const [i, name] of d.labels.entries()) {
    d.press(i);
    assert.equal(d.name, name);
    assert.equal(d.active, -1);
    d.press("back");
    assert.equal(d.focus, i);
  }
  d.press("back");
  assert.equal(d.description, "Desktop · Favorites");
  openTool(d, "Radios");
  d.press("select");
  assert.equal(d.tickMs, 250);
  d.press("favorites");
  assert.equal(d.tickMs, 0);
  gesture(d, [132, 10]);
  assert.equal(d.name, "Setup");
  d.press(3);
  d.press(0);
  d.press(1);
  assert.ok(render(d).labels.includes("UTC 01:01"));
  d.press(3);
  assert.equal(d.heading, "UTC set");
  d.press("back");
  d.press(4);
  assert.ok(render(d).labels.includes("7. Radios"));
  d.press(3);
  d.press(5);
  d.press("back");
  d.press("back");
  assert.deepEqual(d.labels, ["Radios", "Battery", "Themes", "System", "Setup"]);
  d.press("desktop");
  assert.ok(render(d).labels.includes("01:01"));
  d.press("select");
  d.press(1);
  assert.deepEqual(d.labels, ["Nearby", "Radios", "FSK", "LoRaWAN"]);
  d.press("back");
  d.press(5);
  d.press(0);
  assert.equal(d.name, "Setup");
  d.press("back");
  assert.equal(d.description, "Settings · Device setup");
  assert.deepEqual(new Preview.Device().favorites, [2, 6, 7, 8]);
});

test("Home requires a fresh simulated reading, supports Cancel and clears on Back", () => {
  const d = new Preview.Device();
  openTool(d, "Home");
  assert.equal(d.name, "Home");
  d.press(1);
  assert.equal(d.active, -1);
  d.press(0);
  assert.ok(render(d).labels.includes("Cancel"));
  d.press(0);
  d.tick();
  assert.equal(d.tickMs, 0);
  d.press(0);
  const held = d.state;
  d.tick();
  d.press(1, held);
  assert.ok(render(d).labels.includes("Home   Light OFF"));
  d.press(1);
  d.tick();
  assert.ok(render(d).labels.includes("Home   Light ON"));
  for (let i = 0; i < 20; i++) d.tick();
  assert.ok(render(d).labels.includes("Select Read"));
  d.press(0);
  d.press("back");
  assert.equal(d.tickMs, 0);
});

test("Mesh simulates a three-node hop, keeps live mode locked and clears on timeout", () => {
  const d = new Preview.Device();
  openTool(d, "Mesh");
  assert.equal(d.name, "Mesh");
  d.press(0);
  assert.ok(render(d).labels.includes("Mesh locked"));
  d.press(3);
  assert.equal(d.tickMs, 0);
  openTool(d, "Mesh", false, true);
  d.press(0);
  assert.ok(render(d).labels.includes("Radio off"));
  d.press(2);
  d.press(3);
  assert.ok(render(d).labels.includes("Demo: A > relay > B"));
  assert.equal(d.state.inbox, "On my way");
  for (let i = 0; i < 60; i++) d.tick();
  assert.ok(render(d).labels.includes("Timed out"));
  assert.equal(d.state.inbox, undefined);
  d.press(0);
  d.press("back");
  assert.equal(d.tickMs, 0);
  assert.deepEqual(d.state, {});
});

test("Music edits eight beats, keeps the draft on Back and stops after one pass", () => {
  const d = new Preview.Device();
  openTool(d, "Music");
  assert.equal(d.name, "Music");
  assert.ok(render(d).labels.includes("Muted"));
  d.press(8);
  assert.equal(d.tickMs, 0);
  for (let i = 0; i < 8; i++) {
    for (let j = 0; j <= i; j++) d.press(i);
  }
  assert.deepEqual(d.labels.slice(0, 8), ["C5", "D5", "E5", "F5", "G5", "A5", "B5", "C6"]);
  d.press(7);
  assert.equal(d.labels[7], "Rest");
  for (let i = 0; i < 20; i++) d.press(10);
  assert.ok(render(d).labels.includes("180 BPM"));
  for (let i = 0; i < 20; i++) d.press(9);
  d.press(d.hit(25, 115));
  assert.equal(d.tickMs, 1000);
  const held = d.state;
  for (let i = 0; i < 8; i++) {
    assert.equal(d.state.beat, i);
    d.press(0);
    d.press(10);
    assert.equal(d.labels[0], "C5");
    assert.ok(render(d).labels.includes("60 BPM"));
    d.tick();
  }
  d.press(8, held);
  assert.equal(d.tickMs, 0);
  d.press(8);
  assert.ok(render(d).labels.includes("Stop"));
  d.press("select");
  assert.equal(d.tickMs, 0);
  d.press(8);
  d.press("back");
  assert.equal(d.tickMs, 0);
  d.press("select");
  assert.equal(d.labels[0], "C5");
  assert.ok(render(d).labels.includes("60 BPM"));
});

test("Remote switches TV and AC layouts with the title tile", () => {
  const d = new Preview.Device();
  openTool(d, "Remote");
  assert.ok(render(d).labels.includes("TV > AC"));
  d.press(d.hit(116, 16));
  assert.deepEqual(d.labels, ["Off", "Fan only", "Cool 22 C", "Cool 24 C", "AC > TV"]);
  assert.ok(render(d).labels.includes("No remote configured"));
  d.press("select");
  assert.ok(render(d).labels.includes("Power"));
});

test("Nearby simulates Find without a connection and drops the stale Stop", () => {
  const d = new Preview.Device();
  openTool(d, "Nearby");
  d.press(0);
  const held = d.state;
  assert.ok(render(d).labels.includes("Simulation only"));
  for (let i = 0; i < 3; i++) d.tick();
  assert.ok(render(d).labels.includes("Here I am!"));
  d.tick();
  assert.ok(render(d).labels.includes("Wi-Fi: Wolfy"));
  for (let i = 4; i < 120; i++) d.tick();
  d.press(0, held);
  assert.ok(render(d).labels.includes("Timed out"));
});

test("Nearby simulates a temporary nonconnecting beacon and consumes a held Stop", () => {
  const d = new Preview.Device();
  openTool(d, "Nearby");
  assert.equal(d.tickMs, 0);
  assert.ok(render(d).labels.includes("Beacon"));
  d.press(d.hit(180, 80));
  assert.equal(d.tickMs, 1000);
  assert.equal(d.labels[2], "Stop");
  const held = d.state;
  for (let i = 0; i < 119; i++) d.tick();
  assert.ok(render(d).labels.includes("Wolfy-DEB064"));
  assert.ok(render(d).labels.includes("Simulation only"));
  d.tick();
  d.press(2, held);
  assert.equal(d.tickMs, 0);
  assert.ok(render(d).labels.includes("Timed out"));
  d.press(2);
  d.press(1);
  assert.equal(d.tickMs, 1000);
  assert.ok(!render(d).labels.includes("Wolfy-DEB064"));
  d.press(2);
  d.press("back");
  assert.equal(d.tickMs, 0);
});

test("Radio Pulse scrolls 50 samples and reacts to distinct peaks using the selected theme", () => {
  const d = new Preview.Device();
  const selected = {
    frames: theme.frames,
    palette: theme.palette.with(3, [249, 160, 112]).with(7, [136, 232, 224]),
    sequences: theme.sequences.with(0, [6]).with(7, [11])
  };
  openTool(d, "Radios");
  assert.ok(render(d).labels.includes("LoRa needs antenna"));
  d.press(d.hit(170, 35));
  assert.ok(render(d).labels.includes("Mean"));
  d.press(d.hit(60, 110));
  const first = render(d, selected);
  for (const label of ["LoRa 868 MHz", "Stop", "802.15.4", "Listening", "-109 dBm", "Peaks >"])
    assert.ok(first.labels.includes(label));
  assert.deepEqual(first.labels.slice(-3), ["--", "--", "--"]);
  assert.deepEqual(first.icons, [6]);
  assert.deepEqual(first.bars, [[157, 4, "#88e8e0"]]);
  assert.deepEqual(render(d, selected), first);
  for (let i = 0; i < 4; i++) d.tick();
  const peak = render(d, selected);
  assert.deepEqual(peak.labels.slice(-3), ["-79", "--", "--"]);
  assert.deepEqual(peak.bars.at(-1), [157, 12, "#f9a070"]);
  assert.deepEqual(peak.ears, [[141, "#f9a070"], [148, "#f9a070"]]);
  assert.deepEqual(peak.icons, [11]);
  d.tick();
  assert.deepEqual(render(d).labels.slice(-3), ["-68", "--", "--"]);
  d.tick();
  assert.deepEqual(render(d, selected).icons, [11]);
  d.tick();
  assert.deepEqual(render(d, selected).icons, [6]);
  assert.deepEqual(render(d, selected).ears, []);
  for (let i = 8; i < 50; i++) d.tick();
  const full = render(d);
  assert.deepEqual(full.labels.slice(-3), ["-55", "-68", "-43"]);
  assert.equal(full.bars.length, 50);
  assert.equal(full.bars[0][0], 10);
  d.tick();
  const rolled = render(d);
  assert.deepEqual(rolled.bars.slice(0, -1), full.bars.slice(1).map(([x, h, color]) => [x - 3, h, color]));
});

test("Radio Pulse keeps thin custom sprites visible on every pixel alignment", () => {
  const d = new Preview.Device();
  openTool(d, "Radios");
  d.press(0);
  for (const [x, y] of [[1, 1], [0, 1], [1, 0], [0, 0]]) {
    const frame = new Uint8ClampedArray(80 * 80 * 4);
    frame[(y * 80 + x) * 4 + 3] = 255;
    assert.deepEqual(render(d, { ...theme, frames: [frame] }).icons, [0]);
  }
});

test("Stop, mode switches, Back and the one-minute limit clear Radio Pulse", () => {
  const d = new Preview.Device();
  openTool(d, "Radios");
  for (const action of ["select", 1, "back", "timeout"]) {
    d.press(0);
    assert.deepEqual(d.state.pulse.peaks, []);
    assert.ok(render(d).labels.includes("Mean"));
    for (let i = 1; i < 60000 / Preview.pulseMs; i++) d.tick();
    assert.equal(render(d).bars.length, 50);
    if (action === "timeout") {
      const held = d.state;
      d.tick();
      d.press(d.hit(180, 40), held);
      assert.equal(d.active, -1);
      d.press("select", held);
      assert.equal(d.active, -1);
    } else d.press(action);
    d.tick();
    assert.equal(d.state.pulse, undefined);
    if (action === "back") {
      assert.equal(d.open, false);
      d.press("select");
    }
    const { labels, icons, bars } = render(d);
    assert.ok(labels.includes("LoRa needs antenna"));
    assert.ok(labels.includes(action === 1 ? "Ch 15" : action === "timeout" ? "Timed out" : "Radios off"));
    assert.deepEqual(d.labels.slice(0, 2), ["LoRa", action === 1 ? "Stop" : "802.15.4"]);
    assert.deepEqual(icons, []);
    assert.deepEqual(bars, []);
  }
  d.press("select");
  assert.ok(render(d).labels.includes("Listening"));
});

test("LoRa threshold and five summaries survive Back with no radio restart", () => {
  const d = new Preview.Device();
  openTool(d, "Radios");
  d.press(0);
  for (let i = 1; i < 5; i++) d.tick();
  assert.ok(render(d).labels.includes("HIGH"));
  d.press(2);
  assert.equal(d.threshold, -75);
  assert.ok(!render(d).labels.includes("HIGH"));
  d.press("back");
  assert.deepEqual(d.history[0], { count: 5, min: -111, mean: -103, max: -79 });
  d.press("select");
  assert.equal(d.tickMs, 0);
  d.press(3);
  assert.ok(render(d).labels.includes("LoRa 1/1  5 samples >"));
  for (let n = 1; n <= 6; n++) {
    d.press(0);
    for (let i = 1; i < n; i++) d.tick();
    d.press(0);
  }
  assert.equal(d.history.length, 5);
  for (let i = 0; i < 5; i++) {
    d.press(3);
    assert.ok(render(d).labels.includes("LoRa " + (i + 1) + "/5  " + (6 - i) + " samples >"));
    assert.equal(d.active, -1);
  }
  d.press(3);
  assert.ok(render(d).labels.includes("Radios off"));
});

test("energy cycles 16 independent channels, waits for samples and stops on time", () => {
  const d = new Preview.Device();
  openTool(d, "Radios");
  d.press(1);
  assert.equal(d.tickMs, 250);
  const energy = d.state.energy;
  const initial = energy.dbm;
  for (let i = 1; i <= 16; ++i) {
    d.press(d.hit(180, 80));
    assert.equal(energy.channel, 11 + (4 + i) % 16);
    assert.ok(render(d).labels.includes("-- dBm"));
    d.tick();
    assert.ok(render(d).labels.includes(energy.dbm + " dBm"));
  }
  assert.equal(Object.keys(energy.channels).length, 16);
  assert.equal(energy.channels[15].count, 2);
  assert.equal(energy.channels[15].mean, -Math.round(-(initial + energy.dbm) / 2));
  const held = d.state;
  for (let i = 17; i <= 240; i++) d.tick();
  d.press(2, held);
  assert.equal(d.threshold, -80);
  assert.equal(d.tickMs, 0);
  assert.equal(d.state.energy, undefined);
  assert.ok(render(d).labels.includes("Timed out"));
  d.press(1);
  d.press(2);
  d.press(0);
  assert.equal(d.state.energy, undefined);
  d.press(1);
  assert.equal(d.state.energy.channel, 15);
  d.press(3);
  assert.ok(render(d).labels.includes("802.15.4 Ch 15  " + initial + " dBm"));
});

test("representative examples use the firmware control positions and local state", () => {
  const d = new Preview.Device();
  function open(name) {
    d.press("back");
    openTool(d, name);
    assert.equal(d.active, -1);
  }
  function tap(x, y, expected) {
    const key = d.hit(x, y);
    assert.notEqual(key, undefined);
    d.press(key);
    const { labels } = render(d);
    assert.ok(labels.includes(expected), d.name + " missing " + expected);
  }
  open("Focus");
  tap(180, 110, "Timer");
  tap(120, 110, "06:00");
  tap(180, 40, "Running");
  tap(180, 40, "Paused");
  tap(180, 75, "Ready");
  open("Motion");
  tap(200, 55, "1.21 g");
  tap(200, 115, "Stopped");
  open("Games");
  tap(190, 110, "Echo Pass");
  tap(190, 40, "Remember");
  tap(190, 40, "Start");
  tap(190, 75, "Moon Net");
  tap(190, 40, "1/4");
  open("Scope");
  tap(190, 40, "Live");
  tap(190, 80, "D3");
  tap(190, 110, "Auto");
  tap(190, 40, "Held");
  open("Sensors");
  tap(190, 110, "Qwiic 0x4A");
  tap(190, 40, "23.50 C");
  tap(190, 80, "Off");
  for (const name of ["Air Mouse", "Media"]) {
    open(name);
    tap(160, 80, "Pair your computer");
    tap(45, 80, "Demo: Paired");
    tap(160, 80, name === "Media" ? "Play/Pause" : "Left");
    tap(160, 120, name === "Media" ? "Demo: Vol +" : "Demo: Right");
    tap(45, 80, "Pair your computer");
  }
  open("Walkie");
  tap(140, 110, "Ready");
  tap(135, 80, "On my way");
  tap(190, 80, "A > B  Sent locally  RF locked");
  tap(70, 80, "On my way");
  tap(70, 110, "Add B");
  tap(130, 110, "ReadyB");
  tap(10, 78, "Local demo");
  open("LoRaWAN");
  tap(190, 110, "Confirm antenna");
  tap(190, 50, "Antenna OK");
  tap(190, 80, "Demo joined");
  tap(190, 110, "Demo sent");
  open("FSK");
  tap(100, 80, "B > A");
  tap(180, 80, "Pair 2");
  tap(20, 80, "Demo RX  TX locked");
  tap(20, 115, "In 42    Out 1");
  tap(200, 115, "Demo RX  TX locked");
  tap(20, 80, "In -    Out 0");
  open("Library");
  tap(190, 95, "Night");
  tap(45, 120, "Demo: restore settings?");
  tap(45, 120, "USB");
  open("Update");
  tap(190, 110, "Signed firmware only");
  tap(45, 110, "Cancel");
  tap(45, 110, "Start USB");
  tap(45, 110, "Demo: verified v2");
  tap(190, 110, "Simulation complete");
});


test("LoRa Chat simulates a two-way demo and expires without starting a radio", () => {
  const d = new Preview.Device();
  openTool(d, "LoRa Chat");
  assert.ok(render(d).labels.includes("LoRa TX locked"));
  d.press(0);
  assert.equal(d.active, -1);
  assert.ok(render(d).labels.includes("Pair unavailable"));
  openTool(d, "LoRa Chat", false, true);
  d.press(0);
  d.press(3);
  d.press(1);
  assert.equal(d.state.inbox[1], "Ready");
  d.press(2);
  d.press(3);
  d.press(1);
  assert.equal(d.state.inbox[0], "On my way");
  assert.equal(d.tickMs, 1000);
  for (let i = 0; i < 59; i++) d.tick();
  const heldStop = d.state;
  d.tick();
  assert.ok(render(d).labels.includes("Timed out"));
  assert.equal(d.tickMs, 0);
  d.press(0, heldStop);
  assert.equal(d.active, -1);
  d.press(0);
  assert.deepEqual(d.state.inbox, []);
  assert.equal(d.state.draft, "Ready");
  d.press("back");
  assert.deepEqual(d.state, {});
});


test("Radio Settings requires region, antenna and explicit TX enable in order", () => {
  const d = new Preview.Device();
  openTool(d, "Radio Settings");
  assert.ok(render(d).labels.includes("TX left 36000 / 36000 ms"));
  d.press(4);
  d.press(3);
  assert.ok(!d.radio.antenna && !d.radio.tx);
  d.press(0);
  d.press(4);
  assert.ok(!d.radio.tx);
  d.press(3);
  assert.ok(!d.radio.tx);
  d.press(4);
  assert.ok(d.radio.tx);
  d.press("back");
  d.press("select");
  assert.ok(render(d).labels.includes("TX enabled"));
  d.press(1);
  assert.ok(render(d).labels.includes("LoRa SF8"));
  d.press(2);
  assert.ok(render(d).labels.includes("FSK 25 k"));
  assert.ok(!d.radio.antenna && !d.radio.tx);
  assert.equal(d.tickMs, 0);
});

test("Radio Pair simulates review, cancellation and removal without USB", () => {
  const d = new Preview.Device();
  openTool(d, "Radio Pair");
  d.press(2);
  assert.ok(render(d).labels.includes("Pair two owned boards via Mac"));
  d.press(0);
  assert.ok(render(d).labels.includes("Demo: pair Chat board A?"));
  d.press(0);
  assert.ok(render(d).labels.includes("Cancelled"));
  d.press(1);
  assert.ok(render(d).labels.includes("Remove Chat and Mesh?"));
  d.press(2);
  assert.ok(render(d).labels.includes("Simulated removal"));
  d.press("back");
  d.press("select");
  assert.ok(render(d).labels.includes("Chat and Mesh"));
});

test("Meshtastic preview composes and exchanges public text locally", () => {
  const d = new Preview.Device();
  openTool(d, "Meshtastic");
  assert.ok(render(d).labels.includes("Public text  EU868 LongFast"));
  d.press(3);
  assert.equal(d.active, -1);
  d.press(0);
  assert.equal(d.state.draft, "");
  d.press(3);
  assert.equal(d.state.status, "Check text");
  d.press(2);
  d.press(6);
  d.press(7);
  assert.equal(d.state.draft, "Ready");
  d.press(3);
  assert.equal(d.state.status, "Demo sent");
  for (let i = 0; i < 4; i++) d.tick();
  assert.equal(d.state.status, "Demo received");
  d.press(1);
  assert.ok(render(d).labels.includes(d.state.inbox.slice(32)));
  for (let i = 4; i < 60; i++) d.tick();
  assert.deepEqual(d.state, { status: "Timed out" });
  assert.equal(d.active, -1);
});

test("Developer demos require Start, return to their own entry and ignore stale Stop", () => {
  const d = new Preview.Device();
  for (const name of ["Walkie", "LoRa Chat", "Mesh"]) {
    openTool(d, name, true, true);
    assert.deepEqual(d.labels, ["Start demo"]);
    gesture(d, [10, 98]);
    assert.equal(d.tickMs, 1000);
    d.press("next");
    const held = d.state;
    for (let i = 0; i < 60; ++i) d.tick();
    assert.equal(d.focus, 0);
    d.press("select", held);
    assert.equal(d.tickMs, 0);
    assert.ok(render(d).labels.includes("Timed out"));
    d.press("select");
    assert.equal(d.labels[0], "Stop");
    d.press("back");
    assert.equal(d.description, "Developer · " + name + " demo");
    d.press("back");
    assert.equal(d.description, "Settings · Developer");
  }
});

test("pinning the original Walkie ID opens Messages without starting a demo", () => {
  const d = new Preview.Device();
  openTool(d, "Walkie");
  d.press("favorites");
  d.press(4);
  d.press(4);
  assert.ok(render(d).labels.includes("17. Messages"));
  d.press(5);
  d.press("favorites");
  assert.equal(d.labels[0], "Messages");
  d.press("select");
  assert.deepEqual(d.labels, groups.Messages);
  d.press("select");
  assert.equal(d.name, "Meshtastic");
  assert.equal(d.tickMs, 0);
  d.press("back");
  d.press("back");
  assert.equal(d.description, "Favorites · Messages");
});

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
const counts = [5, 2, 0, 3, 4, 3, 4, 3, 0, 5, 2, 3, 3, 3, 3, 4, 4, 4, 2, 11, 6, 3, 3, 8, 4, 5, 3, 8];
const pages = Math.ceil(names.length / 4);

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
  const target = device.rects[device.open ? device.focus : device.tool % 4];
  assert.deepEqual(outlines, target ? [target] : []);
  assert.ok(device.open || labels.includes((device.page + 1) + "/" + pages + " >"));
  return { labels, icons, bars, ears };
}

test("all pages use default order, preserve WFY1 art and ignore empty cells", () => {
  const d = new Preview.Device();
  assert.equal(Preview.toolCount, names.length);
  for (let page = 0; page < pages; page++) {
    assert.equal(d.page, page);
    const { labels, icons } = render(d);
    const entries = names.slice(page * 4, page * 4 + 4);
    assert.deepEqual(labels.slice(-entries.length), entries);
    assert.deepEqual(icons, [[16, 17, 18, 15, 19], [20, 21, 22, 23]][page] || []);
    assert.equal(d.rects.length, entries.length);
    for (let i = entries.length; i < 4; i++) {
      const left = 4 + i % 2 * 119, top = i < 2 ? 35 : 85;
      for (const [x, y] of [[left, top], [left + 112, top + 45]]) {
        assert.equal(d.hit(x, y), undefined);
        d.press(d.hit(x, y));
        assert.equal(d.open, false);
        assert.equal(d.tool, page * 4);
      }
    }
    d.press(d.hit(176, 26));
  }
  assert.equal(d.tool, 0);
});

test("keys and touch reach every control, preserve focus and clear examples on exit", () => {
  const d = new Preview.Device();
  for (const [tool, name] of names.entries()) {
    assert.equal(d.name, name);
    const [x, y, w, h] = d.rects[tool % 4];
    d.press(d.hit(x + w - 1, y + h - 1));
    assert.equal(d.tool, tool);
    assert.ok(d.open && d.description.startsWith(name));
    assert.equal(d.rects.length, counts[tool]);
    assert.equal(d.focus, tool === 0 ? 3 : 0);
    render(d);
    const start = d.focus;
    for (let i = 0; i < d.rects.length; i++) {
      const current = (start + i) % counts[tool];
      assert.equal(d.focus, current);
      d.press("next");
    }
    assert.equal(d.focus, start);
    d.rects.forEach(([a, b, width, height], i) => {
      assert.equal(d.hit(a, b), i);
      assert.equal(d.hit(a + width - 1, b + height - 1), i);
      assert.notEqual(d.hit(a + width, b + height), i);
      d.press(d.hit(a, b));
      if (name === "Walkie" && d.name !== name) d.press("back");
      assert.equal(d.focus, name === "Walkie" && i === 3 ? 0 : i);
      render(d);
    });
    d.press(d.hit(47, 31));
    assert.ok(!d.open && d.active === -1);
    assert.deepEqual(d.state, {});
    assert.equal(d.tool, tool);
    d.press("next");
  }
  assert.equal(d.tool, 0);
});

test("Home requires a fresh simulated reading, supports Cancel and clears on Back", () => {
  const d = new Preview.Device();
  d.press(21);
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
  d.press(24);
  assert.equal(d.name, "Mesh");
  d.press(0);
  assert.ok(render(d).labels.includes("Mesh locked"));
  d.press(3);
  assert.equal(d.tickMs, 0);
  d.press(1);
  assert.ok(render(d).labels.includes("Radio off"));
  d.press(2);
  d.press(3);
  assert.ok(render(d).labels.includes("Demo: A > relay > B"));
  assert.equal(d.state.inbox, "On my way");
  for (let i = 0; i < 60; i++) d.tick();
  assert.ok(render(d).labels.includes("Timed out"));
  assert.equal(d.state.inbox, undefined);
  d.press(1);
  d.press("back");
  assert.equal(d.tickMs, 0);
  assert.deepEqual(d.state, {});
});

test("Music edits eight beats, keeps the draft on Back and stops after one pass", () => {
  const d = new Preview.Device();
  d.press(19);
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
  d.press(0);
  assert.ok(render(d).labels.includes("TV > AC"));
  d.press(d.hit(116, 16));
  assert.deepEqual(d.labels, ["Off", "Fan only", "Cool 22 C", "Cool 24 C", "AC > TV"]);
  assert.ok(render(d).labels.includes("No remote configured"));
  d.press("select");
  assert.ok(render(d).labels.includes("Power"));
});

test("Nearby simulates Find without a connection and drops the stale Stop", () => {
  const d = new Preview.Device();
  d.press(names.indexOf("Nearby"));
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
  d.press(names.indexOf("Nearby"));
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
  d.press(names.indexOf("Radios"));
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
  d.press(names.indexOf("Radios"));
  d.press(0);
  for (const [x, y] of [[1, 1], [0, 1], [1, 0], [0, 0]]) {
    const frame = new Uint8ClampedArray(80 * 80 * 4);
    frame[(y * 80 + x) * 4 + 3] = 255;
    assert.deepEqual(render(d, { ...theme, frames: [frame] }).icons, [0]);
  }
});

test("Stop, mode switches, Back and the one-minute limit clear Radio Pulse", () => {
  const d = new Preview.Device();
  d.press(names.indexOf("Radios"));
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
  d.press(names.indexOf("Radios"));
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
  d.press(names.indexOf("Radios"));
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
    d.press(names.indexOf(name));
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
  tap(10, 78, "Local Demo");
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
  d.press(names.indexOf("LoRa Chat"));
  assert.ok(render(d).labels.includes("LoRa TX locked"));
  d.press(1);
  assert.equal(d.active, -1);
  assert.ok(render(d).labels.includes("Pair unavailable"));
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
  d.press(names.indexOf("Radio Settings"));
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
  d.press(names.indexOf("Radio Pair"));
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
  d.press(names.indexOf("Meshtastic"));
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

test("Walkie opens destinations idle, returns to its selection and keeps the demo available", () => {
  const d = new Preview.Device();
  d.press(names.indexOf("Walkie"));
  assert.deepEqual(d.labels, ["Meshtastic", "Private Chat", "Radio Settings", "Local Demo"]);
  d.press("select");
  assert.equal(d.name, "Meshtastic");
  assert.equal(d.active, -1);
  assert.equal(d.tickMs, 0);
  d.press("back");
  assert.equal(d.name, "Walkie");
  assert.equal(d.focus, 0);
  d.press("next");
  d.press("select");
  assert.equal(d.name, "LoRa Chat");
  assert.equal(d.tickMs, 0);
  d.press("back");
  assert.equal(d.name, "Walkie");
  assert.equal(d.focus, 1);
  d.press(d.hit(25, 115));
  assert.equal(d.name, "Radio Settings");
  assert.equal(d.tickMs, 0);
  assert.ok(!d.radio.france && !d.radio.tx);
  d.press("back");
  d.press("next");
  d.press("select");
  assert.equal(d.name, "Walkie");
  assert.equal(d.focus, 0);
  assert.equal(d.rects.length, 8);
  assert.ok(render(d).labels.includes("Ready"));
  const held = d.state;
  for (let i = 0; i < 60; ++i) d.tick();
  assert.equal(d.focus, 3);
  d.press("select", held);
  assert.equal(d.tickMs, 0);
  assert.ok(render(d).labels.includes("Timed out"));
  d.press("select");
  assert.ok(render(d).labels.includes("Ready"));
  d.press("back");
  assert.ok(!d.open && d.name === "Walkie");
});

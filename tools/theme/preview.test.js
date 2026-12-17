"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const Preview = require("./preview");
const Studio = require("./studio");
const metadata = require("../../themes/Evergreen/theme.json");
const theme = { name: metadata.name, palette: Studio.palette({ colors: Object.values(metadata.colors) }) };
const art = Array.from({ length: 24 }, (_, i) => i);

const names = ["Remote", "Level", "Battery", "Wolfy", "Ports", "Nearby", "Radios", "Themes",
  "System", "Focus", "Motion", "Games", "Scope", "Sensors", "Air Mouse", "Media", "Walkie",
  "Library", "Update"];
const counts = [4, 2, 0, 3, 4, 2, 2, 3, 0, 5, 2, 3, 3, 3, 3, 4, 8, 4, 2];

function render(device) {
  const labels = [], icons = [], outlines = [];
  const ctx = {
    beginPath() {}, fill() {},
    roundRect(x, y, w, h, radius) {
      assert.ok(x >= 0 && y >= 0 && x + w <= 240 && y + h <= 135);
      if (radius === 8 && this.fillStyle === metadata.colors.accent.toLowerCase())
        outlines.push([x, y, w, h]);
    },
    fillText(value, x, y, max) {
      assert.ok(typeof value === "string" && value.length && max > 0);
      assert.ok(x >= 0 && x < 240 && y >= 0 && y < 135);
      labels.push(value);
    },
    drawImage(tile) {
      assert.ok(Number.isInteger(tile) && tile >= 0 && tile < 24);
      icons.push(tile);
    }
  };
  Preview.render(ctx, device, theme, 15, art);
  const target = device.rects[device.open ? device.focus : device.tool % 4];
  assert.deepEqual(outlines, target ? [target] : []);
  assert.ok(device.open || labels.includes((device.page + 1) + "/5 >"));
  return { labels, icons };
}

test("all five pages use default order, preserve WFY1 art and ignore the empty cell", () => {
  const d = new Preview.Device();
  for (let page = 0; page < 5; page++) {
    assert.equal(d.page, page);
    const { labels, icons } = render(d);
    const entries = names.slice(page * 4, page * 4 + 4);
    assert.deepEqual(labels.slice(-entries.length), entries);
    assert.deepEqual(icons, [[16, 17, 18, 15, 19], [20, 21, 22, 23], [], [], []][page]);
    assert.equal(d.rects.length, entries.length);
    if (page === 4) {
      for (const [x, y] of [[123, 85], [184, 110], [235, 130]]) {
        assert.equal(d.hit(x, y), undefined);
        d.press(d.hit(x, y));
        assert.equal(d.open, false);
        assert.equal(d.tool, 16);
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
      assert.equal(d.focus, i);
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
  tap(10, 78, "Ready");
  tap(135, 80, "On my way");
  tap(190, 80, "A > B  Sent locally  RF locked");
  tap(70, 80, "On my way");
  tap(70, 110, "Add B");
  tap(130, 110, "ReadyB");
  tap(10, 78, "LoRa TX locked");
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

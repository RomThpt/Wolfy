"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const Theme = require("./format");
const uploadTheme = require("./serial");

const colors = ["#000000", "#020202", "#121212", "#69F5A9", "#FEFEFE", "#888888", "#221100",
  "#BBFF99", "#11AAFF", "#F5AB25", "#FFAABB", "#111199", "#884411", "#441188", "#FF0000"];
const meta = {
  version: 1, name: "Midnight",
  colors: Object.fromEntries(Theme.colors.map((key, i) => [key, colors[i]])),
  animations: Object.fromEntries(Theme.animations.map((key, i) => [key, [i, 1, 0, 15]]))
};

// Place an accent, a near-red and a transparent pixel in each tile. Mark
// the last row with an extra pixel at the column matching the tile number.
function sheet({ width, height, size }) {
  const data = new Uint8ClampedArray(width * height * 4);
  let tile = 0;
  for (let y = 0; y < height; y += size) {
    for (let x = 0; x < width; x += size) {
      data.set([105, 245, 169, 255, 254, 1, 1, 255, 255, 0, 0, 0], (y * width + x) * 4);
      data.set([255, 0, 0, 255], ((y + size - 1) * width + x + tile++) * 4);
    }
  }
  return { width, height, data };
}

const images = Theme.sheets.map(sheet);
const theme = Theme.encode(meta, ...images);

test("WFY1 layout, RGB565 truncation, frame order, nibble order and CRC-32", () => {
  const { bytes, palette, frames, glyphs } = theme;
  assert.equal(bytes.length, 52324);
  assert.equal(String.fromCharCode(...bytes.slice(0, 12)), "WFY1Midnight");
  assert.ok(bytes.slice(12, 28).every(n => n === 0));
  assert.deepEqual([...bytes.slice(34, 36)], [0xb5, 0x6f]);
  assert.deepEqual(palette[3], [104, 244, 168]);
  assert.deepEqual([...bytes.slice(58, 94)], Object.values(meta.animations).flat());
  assert.deepEqual([...bytes.slice(94, 98)], [0, 0, 0x4f, 0]);
  assert.equal(bytes[51296], 0x4f);
  for (const [tiles, size] of [[frames, 80], [glyphs, 16]]) {
    assert.equal(tiles.length, size === 80 ? 16 : 8);
    tiles.forEach((data, i) => {
      assert.deepEqual([...data.slice(0, 12)], [104, 244, 168, 255, 248, 0, 0, 255, 0, 0, 0, 0]);
      assert.equal(data[((size - 1) * size + i) * 4], 248);
    });
  }
  assert.equal(Theme.crc32(Buffer.from("123456789")), 0xcbf43926);
  assert.equal(new DataView(bytes.buffer).getUint32(52320, true), Theme.crc32(bytes.slice(0, 52320)));
});

test("reject malformed metadata and sheet dimensions", () => {
  for (const name of ["", " ", "é", "x".repeat(24), "\n", 7]) {
    assert.throws(() => Theme.encode({ ...meta, name }, ...images), /name/);
  }
  for (const Idle of [null, 1, [], [0, 1, 2, 16], [1, 2.5, 3, 4], [1, 2, -1, 0]]) {
    assert.throws(() => Theme.encode({ ...meta, animations: { Idle } }, ...images), /Idle/);
  }
  assert.throws(() => Theme.encode({ ...meta, version: 2 }, ...images), /version/);
  assert.throws(() => Theme.encode({ ...meta, colors: {} }, ...images), /background/);
  assert.throws(() => Theme.encode(meta, images[1], images[0]), /sprites/);
  assert.throws(() => Theme.encode(meta, images[0], images[0]), /icons/);
});

test("reject invalid packed input even with a recomputed checksum", () => {
  assert.throws(() => Theme.decode(theme.bytes.slice(1)), /size/);
  const damaged = theme.bytes.slice();
  damaged[52323] ^= 1;
  assert.throws(() => Theme.decode(damaged), /Checksum/);
  for (const [offset, count, byte, error] of [
    [0, 1, 0, /header/], [4, 8, 32, /name/], [4, 1, 255, /name/], [27, 1, 1, /padding/],
    [94, 1, 1, /reserved/], [95, 1, 1, /reserved/], [93, 1, 16, /index/],
    [48096, 3200, 0, /frame 15/], [52192, 128, 0, /Themes icon/]
  ]) {
    const bytes = theme.bytes.slice();
    bytes.fill(byte, offset, offset + count);
    new DataView(bytes.buffer).setUint32(52320, Theme.crc32(bytes.slice(0, 52320)), true);
    assert.throws(() => Theme.decode(bytes), error);
  }
});

test("palette changes preserve indices, update CRC, and respect all nine contrast pairs", () => {
  const edited = Theme.recolor(theme, colors.with(3, "#FF0000"));
  assert.deepEqual(edited.bytes.slice(58, 52320), theme.bytes.slice(58, 52320));
  assert.notDeepEqual(edited.bytes.slice(-4), theme.bytes.slice(-4));
  assert.deepEqual([...edited.frames[0].slice(0, 4)], [248, 0, 0, 255]);
  for (const fg of [3, 4, 5]) {
    for (const bg of [0, 1, 2]) {
      assert.throws(() => Theme.recolor(theme, colors.with(bg, colors[fg])), /contrast/);
    }
  }
  const black = colors.with(1, "#000000").with(2, "#000000");
  Theme.recolor(theme, black.with(3, "#005C10"));
  assert.throws(() => Theme.recolor(theme, black.with(3, "#005C00")), /contrast/);
});

function mockPort(reply) {
  let controller, count = 0;
  return {
    async open(options) { assert.deepEqual(options, { baudRate: 115200 }); },
    readable: new ReadableStream({ start(c) { controller = c; } }),
    writable: new WritableStream({
      write(bytes) {
        const line = reply(bytes, count++);
        if (line === null) return controller.close();
        if (line) {
          controller.enqueue(Buffer.from(line.slice(0, 1)));
          controller.enqueue(Buffer.from(line.slice(1) + "\n"));
        }
      }
    }),
    closed: false,
    async close() {
      assert.ok(!this.readable.locked && !this.writable.locked);
      this.closed = true;
    }
  };
}

test("USB sends one chunk per acknowledgement, including a final 100 bytes", async () => {
  let sent = 0;
  const port = mockPort((chunk, i) => {
    if (!i) {
      assert.equal(Buffer.from(chunk).toString(), "WFY1\n");
      return "READY";
    }
    assert.equal(sent, (i - 1) * 256);
    assert.equal(chunk.length, i === 205 ? 100 : 256);
    assert.deepEqual(chunk, theme.bytes.slice(sent, sent + 256));
    return i === 205 ? "OK" : "NEXT";
  });
  await uploadTheme(port, theme.bytes, n => { sent = n; });
  assert.equal(sent, 52324);
  assert.ok(port.closed);
});

test("USB waits for READY and rejects ERR on the final block", async () => {
  for (const failAt of [0, 205]) {
    const port = mockPort((chunk, i) => {
      if (i === failAt) return "ERR";
      return i ? "NEXT" : "READY";
    });
    let sent = 0;
    await assert.rejects(uploadTheme(port, theme.bytes, n => { sent = n; }), /rejected/);
    assert.equal(sent, failAt ? 52224 : 0);
    assert.ok(port.closed);
  }
});

test("USB fails closed on a rejection, unexpected reply, disconnect or timeout", async () => {
  for (const [reply, error] of [["ERR", /rejected/], ["OK", /Unexpected/], [null, /disconnected/], ["", /timed out/]]) {
    const port = mockPort((chunk, i) => i ? reply : "READY");
    await assert.rejects(uploadTheme(port, theme.bytes, assert.fail, 50), error);
    assert.ok(port.closed);
  }
});

const Studio = require("./studio");
const Preview = require("./preview");

test("offline bundle matches the three Evergreen sources", () => {
  const bundle = require("./evergreen");
  const { readFileSync } = require("node:fs");
  for (const name of ["theme.json", "sprites.png", "icons.png"]) {
    assert.equal(bundle[name], readFileSync(__dirname + "/../../themes/Evergreen/" + name, "base64"));
  }
});

test("studio preserves WFY1, including duplicate colors, edits the final frame, icon and step", () => {
  const original = Theme.recolor(theme, colors.with(14, colors[3]));
  const draft = Studio.unpack(original);
  assert.deepEqual(Studio.pack(draft).bytes, original.bytes);
  draft.name = "Ice";
  draft.sequences[8][3] = 2;
  draft.tiles[15][0] = 8;
  draft.tiles[23][255] = 1;
  const edited = Theme.decode(Studio.pack(draft).bytes);
  assert.equal(edited.name, "Ice");
  assert.equal(edited.sequences[8][3], 2);
  assert.equal(edited.bytes[48096], 0x8f);
  assert.equal(edited.bytes[52319] & 15, 1);
  draft.tiles[23].fill(0);
  assert.throws(() => Studio.pack(draft), /empty Themes icon/);
});

test("draw a continuous stroke, erase and fill without wrapping between rows", () => {
  const tile = new Uint8Array(16);
  Studio.line(tile, { x: 2, y: 3 }, { x: 2, y: 0 }, 3);
  Studio.fill(tile, 3, 5);
  Studio.fill(tile, -1, 7);
  assert.deepEqual([...tile], [0, 0, 3, 5, 0, 0, 3, 5, 0, 0, 3, 5, 0, 0, 3, 5]);
  Studio.line(tile, { x: 2, y: 1 }, { x: 2, y: 1 }, 0);
  assert.equal(tile[6], 0);
});

test("library restores exact bytes and rejects partial, damaged or duplicate archives", () => {
  const second = Theme.recolor(theme, colors, "Second");
  const items = new Map([[theme.name, theme.bytes], [second.name, second.bytes]]);
  assert.deepEqual(Studio.restore(Studio.backup(items)), items);
  const archive = JSON.parse(Studio.backup(items));
  assert.throws(() => Studio.restore(JSON.stringify({ version: 2, themes: [] })));
  archive.themes[1] = archive.themes[0];
  assert.throws(() => Studio.restore(JSON.stringify(archive)), /Duplicate/);
  archive.themes[1] = "A" + archive.themes[1].slice(1);
  assert.throws(() => Studio.restore(JSON.stringify(archive)), /header/);
  archive.themes[1] = "";
  assert.throws(() => Studio.restore(JSON.stringify(archive)), /Invalid/);
});

test("preview preserves launcher focus, ignores empty cells and clears simulated activity", () => {
  const device = new Preview.Device();
  for (let i = 0; i < 50; i++) {
    const tool = i % Preview.toolCount;
    assert.equal(device.tool, tool);
    const [x, y] = device.rects[tool % 4];
    assert.equal(device.hit(x, y), tool);
    device.press("select");
    assert.ok(device.open);
    assert.equal(device.active, -1);
    device.press("select");
    if (device.tool !== tool) {
      device.press(device.hit(0, 0));
      assert.ok(device.open && device.tool === tool);
    }
    device.press(device.hit(0, 0));
    assert.ok(!device.open);
    assert.equal(device.tool, tool);
    assert.equal(device.active, -1);
    device.press("next");
  }
  const pages = Math.ceil(Preview.toolCount / 4);
  const next = (device.page + 1) % pages;
  device.press(device.hit(101, 2));
  assert.equal(device.page, next);
  device.press(3);
  assert.equal(device.press("select"), "Happy");
  assert.equal(device.press(1), "Howl");
});

test("cancelling USB during an exchange closes both streams and sends no other block", async () => {
  const abort = new AbortController();
  let writes = 0;
  const port = mockPort(() => {
    if (++writes === 1) return "READY";
    queueMicrotask(() => abort.abort());
    return "";
  });
  await assert.rejects(uploadTheme(port, theme.bytes, assert.fail, 500, abort.signal), { name: "AbortError" });
  assert.equal(writes, 2);
  assert.ok(port.closed);
});

const Config = require("./config");
function settings() {
  const bytes = Uint8Array.from([87, 70, 83, 49, 1, 0, 3, 0, 0, 2, 6, 7, 8,
    ...Array.from({ length: 32 }, (_, i) => i + 4), 0xa3, 0xff, 0x7d, 0x87]);
  return Config.check(bytes);
}

test("WFS1 matches the device default and rejects damage or invalid settings", () => {
  const file = settings();
  assert.throws(() => Config.check(file.subarray(1)));
  assert.throws(() => Config.check(file.with(48, 0)));
  for (const [index, value] of [[0, 0], [4, 2], [6, 4], [9, 6], [13, 5], [44, 36]]) {
    const bytes = file.with(index, value);
    new DataView(bytes.buffer).setUint32(45, Theme.crc32(bytes.subarray(0, 45)), true);
    assert.throws(() => Config.check(bytes));
  }
});

test("back up in fragments and stop restore at on-device review", async () => {
  const file = settings();
  let controller;
  const port = mockPort(() => {});
  port.readable = new ReadableStream({ start(c) { controller = c; } });
  port.writable = new WritableStream({
    write(bytes) {
      assert.equal(Buffer.from(bytes).toString(), "GET1\n");
      controller.enqueue(file.slice(0, 6));
      controller.enqueue(file.slice(6));
    }
  });
  assert.deepEqual(await Config.transfer(port), file);
  assert.ok(port.closed);
  const target = mockPort(bytes => {
    assert.equal(Buffer.from(bytes.slice(0, 5)).toString(), "PUT1\n");
    assert.deepEqual(bytes.slice(5), file);
    return "REVIEW";
  });
  await Config.transfer(target, file);
  assert.ok(target.closed);
  for (const reply of ["ERR", "OK", null, ""]) {
    const failed = mockPort(() => reply);
    await assert.rejects(Config.transfer(failed, file, undefined, 50));
    assert.ok(failed.closed);
  }
  const cancel = new AbortController();
  const stopped = mockPort(() => { cancel.abort(); });
  await assert.rejects(Config.transfer(stopped, undefined, cancel.signal), /abort/i);
  assert.ok(stopped.closed);
});

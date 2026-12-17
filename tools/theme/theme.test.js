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

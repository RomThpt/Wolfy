"use strict";

// Classic script so index.html also works from file:// without a server.
const Theme = (() => {
  const colors = ["background", "panel", "selected", "accent", "text", "muted", "line",
    "success", "ink1", "ink2", "ink3", "ink4", "ink5", "ink6", "ink7"];
  const animations = ["Idle", "Blink", "Happy", "Howl", "Doze", "Charging", "Tired", "Wake", "Run"];
  const icons = ["Remote", "Level", "Battery", "Companion", "Ports", "Nearby", "Radio", "Themes"];
  const sheets = [
    { name: "sprites.png", width: 320, height: 320, size: 80, offset: 96 },
    { name: "icons.png", width: 128, height: 16, size: 16, offset: 51296 }
  ];
  const checksumOffset = 52320;
  const length = checksumOffset + 4;

  function check(condition, message) {
    if (!condition) throw new Error(message);
  }

  function checkName(name) {
    check(typeof name === "string" && /^[ -~]{1,23}$/.test(name) && name.trim(),
      "Use 1–23 printable ASCII characters for the theme name, including a non-space character.");
  }

  function crc32(bytes) {
    let crc = -1;
    for (const byte of bytes) {
      crc ^= byte;
      for (let bit = 0; bit < 8; ++bit) {
        crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
      }
    }
    return ~crc >>> 0;
  }

  function closest(data, i, palette) {
    if (data[i + 3] === 0) return 0;
    let distance = Infinity;
    let index;
    palette.forEach(([r, g, b], p) => {
      const d = (data[i] - r) ** 2 + (data[i + 1] - g) ** 2 + (data[i + 2] - b) ** 2;
      if (d < distance) {
        distance = d;
        index = p + 1;
      }
    });
    return index;
  }

  function packSheet(bytes, palette, image, { name, width, height, size, offset }) {
    check(image?.width === width && image.height === height && image.data.length === width * height * 4,
      `${name} must be ${width} × ${height} pixels.`);
    const columns = width / size;
    for (let tile = 0; tile < width * height / (size * size); ++tile) {
      const left = (tile % columns) * size;
      const top = Math.floor(tile / columns) * size;
      for (let y = top; y < top + size; ++y) {
        for (let x = left; x < left + size; x += 2) {
          const i = (width * y + x) * 4;
          bytes[offset++] = (closest(image.data, i, palette) << 4) | closest(image.data, i + 4, palette);
        }
      }
    }
  }

  function setColor(view, i, hex) {
    check(typeof hex === "string" && /^#[0-9a-f]{6}$/i.test(hex), `Set colors.${colors[i]} to #RRGGBB.`);
    const [r, g, b] = hex.slice(1).match(/../g).map(pair => parseInt(pair, 16));
    view.setUint16(28 + i * 2, ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3), true);
    return [r, g, b];
  }

  function recolor(theme, hexColors, name = theme.name) {
    checkName(name);
    const bytes = new Uint8Array(theme.bytes);
    bytes.fill(0, 4, 28);
    bytes.set(new TextEncoder().encode(name), 4);
    const view = new DataView(bytes.buffer);
    colors.forEach((key, i) => setColor(view, i, hexColors[i]));
    view.setUint32(checksumOffset, crc32(bytes.subarray(0, checksumOffset)), true);
    return decode(bytes);
  }

  function encode(meta, sprites, strip) {
    check(meta?.version === 1, "Set version to 1 in theme.json.");
    checkName(meta.name);
    const bytes = new Uint8Array(length);
    const view = new DataView(bytes.buffer);
    bytes.set(new TextEncoder().encode("WFY1" + meta.name));
    const palette = colors.map((key, i) => setColor(view, i, meta.colors?.[key]));
    animations.forEach((key, i) => {
      const frames = meta.animations?.[key];
      check(Array.isArray(frames) && frames.length === 4 &&
        frames.every(n => Number.isInteger(n) && n >= 0 && n < 16),
        `Set animations.${key} to four frame numbers from 0 to 15.`);
      bytes.set(frames, 58 + i * 4);
    });
    packSheet(bytes, palette, sprites, sheets[0]);
    packSheet(bytes, palette, strip, sheets[1]);
    view.setUint32(checksumOffset, crc32(bytes.subarray(0, checksumOffset)), true);
    return decode(bytes);
  }

  function unpackSheet(bytes, palette, { name, width, height, size, offset }) {
    const count = size * size;
    return Array.from({ length: width * height / count }, (_, tile) => {
      const data = new Uint8ClampedArray(count * 4);
      let visible = false;
      for (let i = 0; i < count; ++i) {
        const pair = bytes[offset + ((tile * count + i) >> 1)];
        const index = i % 2 ? pair & 15 : pair >> 4;
        if (index) {
          data.set(palette[index - 1], i * 4);
          data[i * 4 + 3] = 255;
          visible = true;
        }
      }
      check(visible, `${name} has an empty ${size === 80 ? "frame " + tile : icons[tile] + " icon"}.`);
      return data;
    });
  }

  function decode(bytes) {
    check(bytes.length === length && String.fromCharCode(...bytes.subarray(0, 4)) === "WFY1",
      "Invalid Wolfy Theme v1 header or size.");
    const view = new DataView(bytes.buffer, bytes.byteOffset, length);
    check(crc32(bytes.subarray(0, checksumOffset)) === view.getUint32(checksumOffset, true),
      "Checksum mismatch. Export the theme again.");
    const end = bytes.indexOf(0, 4);
    check(end < 28 && end >= 4 && bytes.subarray(end, 28).every(n => !n) && !bytes[94] && !bytes[95],
      "Invalid name padding or reserved bytes.");
    const name = String.fromCharCode(...bytes.subarray(4, end));
    checkName(name);
    const palette = colors.map((key, i) => {
      const v = view.getUint16(28 + i * 2, true);
      return [(v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3];
    });
    const luma = palette.map(([r, g, b]) => Math.floor((299 * r + 587 * g + 114 * b) / 1000));
    for (const fg of ["text", "accent", "muted"]) {
      for (const bg of ["background", "panel", "selected"]) {
        check(Math.abs(luma[colors.indexOf(fg)] - luma[colors.indexOf(bg)]) >= 55,
          `Increase contrast between ${fg} and ${bg} (minimum brightness difference 55).`);
      }
    }
    check(bytes.subarray(58, 94).every(n => n < 16), "Invalid animation frame index.");
    const sequences = animations.map((_, i) => bytes.slice(58 + i * 4, 62 + i * 4));
    const [frames, glyphs] = sheets.map(sheet => unpackSheet(bytes, palette, sheet));
    return { bytes, name, palette, sequences, frames, glyphs };
  }

  return { colors, animations, icons, sheets, length, crc32, closest, encode, decode, recolor };
})();

if (typeof module !== "undefined") module.exports = Theme;

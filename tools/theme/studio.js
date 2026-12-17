"use strict";

const Studio = (() => {
  const codec = typeof module === "undefined" ? Theme : require("./format");
  const storageKey = "wolfy.studio.v1";

  function hex(rgb) {
    return "#" + rgb.map(c => c.toString(16).padStart(2, "0")).join("");
  }

  // Keep the palette indices even if two swatches have the same RGB565 value.
  function unpack(theme) {
    const tiles = codec.sheets.flatMap(({ width, height, size, offset }) => {
      const area = size * size;
      return Array.from({ length: width * height / area }, (_, n) =>
        Uint8Array.from({ length: area }, (_, i) => {
          const pair = theme.bytes[offset + ((n * area + i) >> 1)];
          return i % 2 ? pair & 15 : pair >> 4;
        }));
    });
    return { name: theme.name, colors: theme.palette.map(hex), tiles, sequences: theme.sequences };
  }

  function pack({ name, colors, tiles, sequences }) {
    const bytes = new Uint8Array(codec.length);
    bytes.set(new TextEncoder().encode("WFY1"));
    sequences.forEach((sequence, i) => bytes.set(sequence, 58 + i * 4));
    let offset = codec.sheets[0].offset;
    for (const tile of tiles) {
      for (let i = 0; i < tile.length; i += 2) bytes[offset++] = tile[i] << 4 | tile[i + 1];
    }
    return codec.recolor({ bytes }, colors, name);
  }

  function palette(draft) {
    return draft.colors.map(hex => hex.slice(1).match(/../g).map(c => parseInt(c, 16)));
  }

  function line(tile, from, to, ink) {
    const side = Math.sqrt(tile.length);
    const dx = to.x - from.x, dy = to.y - from.y;
    const steps = Math.max(Math.abs(dx), Math.abs(dy), 1);
    for (let i = 0; i <= steps; i++) {
      const x = Math.round(from.x + dx * i / steps);
      const y = Math.round(from.y + dy * i / steps);
      tile[y * side + x] = ink;
    }
  }

  function fill(tile, start, ink) {
    const before = tile[start], side = Math.sqrt(tile.length);
    if (before === undefined || before === ink) return;
    const stack = [start];
    while (stack.length) {
      const i = stack.pop();
      if (tile[i] !== before) continue;
      tile[i] = ink;
      if (i % side) stack.push(i - 1);
      if ((i + 1) % side) stack.push(i + 1);
      stack.push(i - side, i + side);
    }
  }

  function fromBase64(encoded) {
    return Uint8Array.from(atob(encoded), c => c.charCodeAt(0));
  }

  function backup(library) {
    return JSON.stringify({ version: 1, themes: [...library.values()].map(bytes =>
      btoa(String.fromCharCode(...bytes))) });
  }

  // Validate the entire archive before changing either storage or the open draft.
  function restore(json) {
    const archive = JSON.parse(json);
    if (archive?.version !== 1 || !Array.isArray(archive.themes)) {
      throw new Error("Choose a Wolfy Studio library backup.");
    }
    const library = new Map();
    for (const item of archive.themes) {
      if (typeof item !== "string" || item.length !== Math.ceil(codec.length / 3) * 4) {
        throw new Error("Invalid theme in backup.");
      }
      const { name, bytes } = codec.decode(fromBase64(item));
      if (library.has(name)) throw new Error("Duplicate theme in backup.");
      library.set(name, bytes);
    }
    return library;
  }

  return { hex, palette, pack, unpack, line, fill, fromBase64, backup, restore, storageKey };
})();

if (typeof module !== "undefined") module.exports = Studio;

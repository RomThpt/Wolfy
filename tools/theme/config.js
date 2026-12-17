"use strict";

const Config = ((codec, usb) => {
  const size = 49;
  function check(bytes) {
    const favorites = bytes.subarray(9, 13), order = bytes.subarray(13);
    if (bytes.length !== size || String.fromCharCode(...bytes.subarray(0, 4)) !== "WFS1" ||
        codec.crc32(bytes.subarray(0, 45)) !== new DataView(bytes.buffer, bytes.byteOffset).getUint32(45, true))
      throw new Error("Choose an intact Wolfy settings file (.wfs).");
    const slots = order.subarray(0, 32);
    if (bytes[4] !== 1 || bytes[5] > 1 || bytes[6] < 1 || bytes[6] > 3 || bytes[7] > 1 || bytes[8] > 1 ||
        favorites.some(id => id >= 36) || new Set(favorites).size !== 4 ||
        slots.some(id => id < 4 || id >= 36) || new Set(slots).size !== 32)
      throw new Error("Invalid settings. Export a new backup from Wolfy.");
    return bytes;
  }

  async function transfer(port, backup, signal, timeout = 5000) {
    const command = new TextEncoder().encode(backup ? "PUT1\n" : "GET1\n");
    if (backup) {
      const request = new Uint8Array([...command, ...check(backup)]);
      return usb(port, timeout, signal, send => send(request, "REVIEW"));
    }
    return check(await usb(port, timeout, signal, send => send(command, size)));
  }
  return { size, check, transfer };
})(typeof module === "undefined" ? Theme : require("./format"),
   typeof module === "undefined" ? withUsb : require("./serial").withUsb);

if (typeof module !== "undefined") module.exports = Config;

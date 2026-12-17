"use strict";

// Shared between Node and the local Web Serial page. No network or key discovery.
const Firmware = (() => {
  const spki = "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEGKLa6fW5vLl8WJZa0eTDX+Ssm/qK" +
               "uVylh57frWlHQXwP/3fGFphSt3kmkAYsUtoKHu1qqeakAHDW/KutgJvtqQ==";
  const publicKey = Uint8Array.from(atob(spki), c => c.charCodeAt(0));
  const limit = 0x300000;
  const encode = text => new TextEncoder().encode(text);
  const digest = async data => new Uint8Array(await crypto.subtle.digest("SHA-256", data));
  const equal = (a, b) => a.length === b.length && a.every((byte, i) => byte === b[i]);
  const view = bytes => new DataView(bytes.buffer, bytes.byteOffset, bytes.length);

  async function manifest(image) {
    const data = view(image);
    if (image.length < 320 || image.length > limit || image[0] !== 0xe9 ||
        !image[1] || image[1] > 16 || data.getUint16(12, true) !== 13 ||
        image[23] !== 1 || data.getUint32(32, true) !== 0xabcd5432) {
      throw new Error("Expected an ESP32-C6 application image.");
    }
    let end = 24;
    for (let i = 0; i < image[1]; ++i) {
      if (end + 8 > image.length) throw new Error("Invalid segment.");
      end += 8 + data.getUint32(end + 4, true);
    }
    if (Math.ceil((end + 1) / 16) * 16 + 32 !== image.length ||
        !equal(await digest(image.subarray(0, -32)), image.subarray(-32))) {
      throw new Error("Invalid application size or checksum.");
    }

    // Only the canonical, NUL-terminated release string linked into UpdateApp.
    const marker = encode("Wolfy:Nesso-N1:build=");
    let offset, version;
    for (let i = image.indexOf(marker[0]); i >= 0; i = image.indexOf(marker[0], i + 1)) {
      if (!equal(marker, image.subarray(i, i + marker.length))) continue;
      const start = i + marker.length;
      const digits = String.fromCharCode(...image.subarray(start, start + 11));
      const match = /^([1-9][0-9]{0,9})\0/.exec(digits);
      if (!match) continue;
      if (offset !== undefined) throw new Error("Ambiguous Wolfy version.");
      offset = i;
      version = Number(match[1]);
    }
    if (!version || version > 0xffffffff) throw new Error("Missing Nesso N1 release marker.");
    const header = new Uint8Array(64);
    header.set(encode("WUP1:ArduinoNessoN1"));
    view(header).setUint32(20, offset, true);
    view(header).setUint32(24, version, true);
    view(header).setUint32(28, image.length, true);
    header.set(await digest(image), 32);
    return header;
  }

  async function verify(bytes) {
    if (bytes.length <= 128 || bytes.length > limit + 128) throw new Error("Invalid package size.");
    const key = await crypto.subtle.importKey("spki", publicKey,
      { name: "ECDSA", namedCurve: "P-256" }, false, ["verify"]);
    const header = bytes.subarray(0, 64);
    if (!await crypto.subtle.verify({ name: "ECDSA", hash: "SHA-256" }, key,
                                    bytes.subarray(64, 128), header)) {
      throw new Error("Invalid owner signature.");
    }
    if (!equal(header, await manifest(bytes.subarray(128)))) throw new Error("Invalid manifest.");
    return view(header).getUint32(24, true);
  }
  return { limit, publicKey, manifest, verify };
})();

if (typeof module !== "undefined") module.exports = Firmware;

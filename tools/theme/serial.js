"use strict";

async function uploadTheme(port, bytes, onProgress, timeout = 5000, signal) {
  let reader, writer;

  async function exchange(data, expected) {
    await writer.write(data);
    let line = "";
    while (true) {
      const { value, done } = await reader.read();
      if (done) throw new Error("USB disconnected.");
      for (let i = 0; i < value.length; i++) {
        if (value[i] === 10) {
          if (line === "ERR") throw new Error("Wolfy rejected the theme.");
          if (line !== expected || i + 1 !== value.length) throw new Error("Unexpected USB reply.");
          return;
        }
        if (line.length >= 5) throw new Error("Unexpected USB reply.");
        line += String.fromCharCode(value[i]);
      }
    }
  }

  async function send(data, expected) {
    signal?.throwIfAborted();
    let timer, cancel;
    try {
      await Promise.race([
        exchange(data, expected),
        new Promise((_, reject) => {
          cancel = () => reject(signal.reason);
          signal?.addEventListener("abort", cancel);
          timer = setTimeout(() => reject(new Error("USB timed out.")), timeout);
        })
      ]);
    } finally {
      clearTimeout(timer);
      signal?.removeEventListener("abort", cancel);
    }
  }

  signal?.throwIfAborted();
  await port.open({ baudRate: 115200 });
  try {
    reader = port.readable.getReader();
    writer = port.writable.getWriter();
    await send(new TextEncoder().encode("WFY1\n"), "READY");
    for (let i = 0; i < bytes.length; i += 256) {
      const chunk = bytes.subarray(i, i + 256);
      await send(chunk, chunk.length === 256 ? "NEXT" : "OK");
      onProgress(i + chunk.length);
    }
  } finally {
    await reader?.cancel().catch(() => {});
    reader?.releaseLock();
    writer?.releaseLock();
    await port.close();
  }
}

if (typeof module !== "undefined") module.exports = uploadTheme;

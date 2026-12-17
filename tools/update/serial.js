"use strict";

async function stageFirmware(port, bytes, signal, progress, timeout = 10000) {
  let reader, writer;
  async function exchange(data, expected) {
    await writer.write(data);
    let offset = 0;
    while (offset < expected.length) {
      const { done, value } = await reader.read();
      if (done) throw new Error("USB disconnected.");
      for (const byte of value) {
        if (byte !== expected.charCodeAt(offset++)) {
          throw new Error("Transfer rejected. Check Wolfy and the installed version.");
        }
      }
    }
  }

  async function send(data, expected) {
    signal.throwIfAborted();
    let timer, cancel;
    try {
      await Promise.race([
        exchange(data, expected),
        new Promise((_, reject) => {
          cancel = () => reject(signal.reason);
          signal.addEventListener("abort", cancel);
          timer = setTimeout(() => reject(new Error("USB timed out. Check Wolfy.")), timeout);
        })
      ]);
    } finally {
      clearTimeout(timer);
      signal.removeEventListener("abort", cancel);
    }
  }

  signal.throwIfAborted();
  await port.open({ baudRate: 115200 });
  try {
    reader = port.readable.getReader();
    writer = port.writable.getWriter();
    await send(bytes.subarray(0, 128), "READY\n");
    for (let i = 128; i < bytes.length; i += 256) {
      const block = bytes.subarray(i, i + 256);
      await send(block, i + block.length === bytes.length ? "CHECKED\n" : "NEXT\n");
      progress((i + block.length - 128) / (bytes.length - 128));
    }
  } finally {
    await reader?.cancel().catch(() => {});
    reader?.releaseLock();
    writer?.releaseLock();
    await port.close();
  }
}

if (typeof module !== "undefined") module.exports = stageFirmware;

"use strict";

async function withUsb(port, timeout, signal, session) {
  let reader, writer;

  async function exchange(data, expected) {
    await writer.write(data);
    const binary = typeof expected === "number";
    const reply = new Uint8Array(binary ? expected : Math.max(4, expected.length + 1));
    let used = 0;
    while (used < reply.length) {
      const { value, done } = await reader.read();
      if (done) throw new Error("USB disconnected.");
      if (used + value.length > reply.length) throw new Error("Unexpected USB reply.");
      reply.set(value, used);
      used += value.length;
      if (used >= 4 && String.fromCharCode(...reply.subarray(0, 4)) === "ERR\n")
        throw new Error("Wolfy rejected the transfer.");
      if (!binary && reply.subarray(0, used).includes(10)) break;
    }
    if (binary) return reply;
    if (String.fromCharCode(...reply.subarray(0, used)) !== expected + "\n") throw new Error("Unexpected USB reply.");
  }

  async function send(data, expected) {
    signal?.throwIfAborted();
    let timer, cancel;
    try {
      return await Promise.race([
        new Promise((_, reject) => {
          cancel = () => reject(signal.reason);
          signal?.addEventListener("abort", cancel);
          timer = setTimeout(() => reject(new Error("USB timed out.")), timeout);
        }),
        exchange(data, expected)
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
    return await session(send);
  } finally {
    await reader?.cancel().catch(() => {});
    reader?.releaseLock();
    writer?.releaseLock();
    await port.close();
  }
}

function uploadTheme(port, bytes, onProgress, timeout = 5000, signal) {
  return withUsb(port, timeout, signal, async send => {
    await send(new TextEncoder().encode("WFY1\n"), "READY");
    for (let i = 0; i < bytes.length; i += 256) {
      const chunk = bytes.subarray(i, i + 256);
      await send(chunk, chunk.length === 256 ? "NEXT" : "OK");
      onProgress(i + chunk.length);
    }
  });
}

if (typeof module !== "undefined") {
  module.exports = uploadTheme;
  module.exports.withUsb = withUsb;
}

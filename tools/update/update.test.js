"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { createHash, createPublicKey, generateKeyPairSync, sign } = require("node:crypto");
const { spawnSync } = require("node:child_process");
const { readFileSync, writeFileSync, mkdtempSync, unlinkSync, rmdirSync, readdirSync } = require("node:fs");
const { tmpdir } = require("node:os");
const { join } = require("node:path");
const Firmware = require("./package");
const stageFirmware = require("./serial");

function image() {
  const app = Buffer.alloc(384);
  app[0] = 0xe9;
  app[1] = 1;
  app[12] = 13;
  app[23] = 1;
  app.writeUInt32LE(304, 28);
  app.writeUInt32LE(0xabcd5432, 32);
  app.write("Wolfy:Nesso-N1:build=2", 100);
  createHash("sha256").update(app.subarray(0, -32)).digest().copy(app, 352);
  return app;
}

test("Node, browser and device pin the same owner public key", () => {
  const pem = readFileSync(join(__dirname, "firmware.pub.pem"));
  const der = createPublicKey(pem).export({ type: "spki", format: "der" });
  assert.deepEqual(Buffer.from(Firmware.publicKey), der);
  const cpp = readFileSync(join(__dirname, "../../firmware/Wolfy/UpdateDevice.h"), "utf8");
  const point = cpp.split("uint8_t key[]{")[1].split("};")[0].match(/0x[0-9a-f]{2}/g);
  assert.deepEqual(Buffer.from(point.map(Number)), der.subarray(-65));
});

test("reject non-app, wrong chip, truncated, damaged, oversized and merged images", async () => {
  for (const offset of [0, 12, 32, 300]) {
    const bad = image();
    bad[offset]++;
    await assert.rejects(Firmware.manifest(bad));
  }
  await assert.rejects(Firmware.manifest(image().subarray(0, 350)));
  await assert.rejects(Firmware.manifest(Buffer.alloc(Firmware.limit + 1)));
  await assert.rejects(Firmware.manifest(Buffer.concat([image(), Buffer.alloc(16)])));
});

test("isolated CLI round trip, untrusted key, signed board mismatch and corruption", async t => {
  const dir = mkdtempSync(join(tmpdir(), "wolfy-update-"));
  t.after(() => {
    for (const file of readdirSync(dir)) unlinkSync(join(dir, file));
    rmdirSync(dir);
  });
  const { privateKey, publicKey } = generateKeyPairSync("ec", { namedCurve: "prime256v1" });
  const der = publicKey.export({ type: "spki", format: "der" }).toString("base64");
  const source = readFileSync(join(__dirname, "package.js"), "utf8");
  writeFileSync(join(dir, "package.js"), source.replace(/const spki = [^;]+;/, `const spki = "${der}";`));
  writeFileSync(join(dir, "firmware.js"), readFileSync(join(__dirname, "firmware.js")));
  writeFileSync(join(dir, "test.pem"), privateKey.export({ type: "pkcs8", format: "pem" }), { mode: 0o600 });
  const app = process.env.WOLFY_TEST_BIN ? readFileSync(process.env.WOLFY_TEST_BIN) : image();
  writeFileSync(join(dir, "app.bin"), app);
  const run = (...args) => spawnSync(process.execPath, ["firmware.js", ...args], { cwd: dir, encoding: "utf8" });
  const signed = run("sign", "app.bin", "test.pem", "release.wup");
  assert.equal(signed.status, 0, signed.stderr);
  assert.equal(run("verify", "release.wup").status, 0);
  assert.notEqual(run("sign", "app.bin", "test.pem", "release.wup").status, 0);
  const bytes = readFileSync(join(dir, "release.wup"));
  await assert.rejects(Firmware.verify(bytes), /signature/);
  const local = require(join(dir, "package.js"));
  assert.equal(await local.verify(bytes), bytes.readUInt32LE(24));
  for (const offset of [0, 18, 24, 28, 32, 66, 128, bytes.length - 1]) {
    const bad = Buffer.from(bytes);
    bad[offset] ^= 1;
    await assert.rejects(local.verify(bad));
  }
  await assert.rejects(local.verify(bytes.subarray(0, -1)));
  await assert.rejects(local.verify(Buffer.concat([bytes, Buffer.alloc(1)])));
  bytes[10]++;
  sign("sha256", bytes.subarray(0, 64), { key: privateKey, dsaEncoding: "ieee-p1363" }).copy(bytes, 64);
  await assert.rejects(local.verify(bytes), /manifest/);
  writeFileSync(join(dir, "foreign.wup"), bytes);
  assert.notEqual(run("verify", "foreign.wup").status, 0);
});

test("USB waits for each reply and closes on success, failure, timeout or cancellation", async () => {
  for (const mode of ["success", "failure", "timeout", "cancel"]) {
    const controller = new AbortController();
    const counts = [];
    let incoming, closed = false;
    const port = {
      async open(options) { assert.equal(options.baudRate, 115200); },
      async close() { closed = true; },
      readable: new ReadableStream({ start(c) { incoming = c; } }),
      writable: new WritableStream({
        write(data) {
          counts.push(data.length);
          if (mode === "timeout") return;
          if (mode === "cancel") return controller.abort();
          const msg = mode === "failure" ? "ERR\n" : ["READY\n", "NEXT\n", "CHECKED\n"][counts.length - 1];
          for (const c of msg) incoming.enqueue(Buffer.from(c));
        }
      })
    };
    let progress = 0;
    const result = stageFirmware(port, Buffer.alloc(128 + 512), controller.signal, p => progress = p, 100);
    if (mode === "success") {
      await result;
      assert.deepEqual(counts, [128, 256, 256]);
      assert.equal(progress, 1);
    } else {
      await assert.rejects(result);
      assert.deepEqual(counts, [128]);
    }
    assert.ok(closed && !port.readable.locked && !port.writable.locked);
  }
});

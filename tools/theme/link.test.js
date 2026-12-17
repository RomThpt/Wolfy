"use strict";

const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const { test } = require("node:test");
const { runInNewContext } = require("node:vm");

test("Wolfy Link polls only status, sends Find once per tap and clears stale readings", async () => {
  const page = readFileSync(require.resolve("../../firmware/Wolfy/LinkPage.h"), "utf8");
  const script = page.split("<script>")[1].split("</script>")[0];
  const elements = { live: {}, level: {}, result: {}, find: {}, charge: {
    setAttribute(name, value) { this[name] = value; }
  } };
  const requests = [], timers = [];
  let battery = 78;
  const fetch = async (path, options) => {
    requests.push([path, options.method, options.headers["X-Wolfy-Link"], options.cache]);
    return { ok: battery !== undefined, json: async () => path === "/status" ? { battery } : { queued: true } };
  };
  await runInNewContext(script, {
    document: { getElementById: id => elements[id], querySelector: () => ({ content: "sample" }) },
    fetch, AbortController, setTimeout(fn, ms) { if (ms === 2000) timers.push(fn); }, clearTimeout() {}
  });
  assert.equal(elements.level.textContent, "78%");
  assert.equal(elements.find.disabled, false);
  await Promise.all([elements.find.onclick(), elements.find.onclick()]);
  assert.deepEqual(requests, [["/status", "GET", "sample", "no-store"], ["/find", "POST", "sample", "no-store"]]);
  assert.match(elements.result.textContent, /Request sent/);
  battery = undefined;
  await timers.shift()();
  await timers.shift()();
  assert.equal(elements.live.textContent, "Offline");
  assert.equal(elements.find.disabled, true);
  assert.equal(elements.level.textContent, "–");
  assert.equal(elements.charge["stroke-dasharray"], "0 100");
  await elements.find.onclick();
  assert.equal(requests.length, 3);
  battery = 0;
  await timers.shift()();
  assert.equal(elements.level.textContent, "0%");
  assert.equal(elements.find.disabled, false);
});

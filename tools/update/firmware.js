"use strict";

const { sign } = require("node:crypto");
const { readFileSync, statSync, writeFileSync } = require("node:fs");
const Firmware = require("./package");

async function main([command, input, keyPath, output, ...extra]) {
  const signing = command === "sign" && keyPath && output;
  if ((!signing && !(command === "verify" && !keyPath)) || !input || extra.length) {
    throw new Error("Usage: node firmware.js sign APP.bin PRIVATE.pem OUTPUT.wup | verify PACKAGE.wup");
  }
  if (statSync(input).size > Firmware.limit + 128) throw new Error("File too large.");
  let bytes = readFileSync(input);
  if (signing) {
    const header = await Firmware.manifest(bytes);
    const signature = sign("sha256", header, {
      key: readFileSync(keyPath), dsaEncoding: "ieee-p1363"
    });
    bytes = Buffer.concat([header, signature, bytes]);
  }
  const version = await Firmware.verify(bytes);
  if (signing) writeFileSync(output, bytes, { flag: "wx" });
  console.log(`Verified Wolfy for Arduino Nesso N1, version ${version}, ${bytes.length - 128} bytes.`);
}

main(process.argv.slice(2)).catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});

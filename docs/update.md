# Signed firmware updates

The [local updater](../tools/update/index.html) verifies packages offline. Open
the file directly, keeping its two scripts beside it. Verification uses Web
Crypto and the owner public key. USB transfer requires Web Serial. There is
no server, external script, automatic port selection or network request.

The receiver is a native app for the Nesso N1. A build must register
`UpdateApp`, supply `UpdateDevice updates` in the device collection, keep the
display awake while `active()` is true and cancel pending input when
`state()` changes. A firmware build without that integration cannot receive
updates or produce the release marker required by the signer.

## Prepare and check a release

Use Node.js 22 or newer and the [tested Arduino toolchain](../README.md).
Start with a reviewed checkout. Increment the positive decimal build number
for each release, including development images distributed to devices.
The default build number is 1. This example builds version 2 without uploading.

```sh
out=$(mktemp -d)
arduino-cli compile -b esp32:esp32:arduino_nesso_n1 \
  --build-property compiler.cpp.extra_flags=-DWOLFY_VERSION=2 \
  --output-dir "$out" firmware/Wolfy
WOLFY_TEST_BIN="$out/Wolfy.ino.bin" node --test tools/update/update.test.js
```

The test signs and verifies a temporary copy using an isolated key pair.
It never uses the release key. Without `WOLFY_TEST_BIN` it uses a synthetic
fixture. Run `make check` for the host receiver, app lifecycle and UI tests.

For an actual release, point `WOLFY_SIGNING_KEY` at the owner's private
P-256 PEM file outside the repository. Keep the key and its backup private.
Only the [public key](../tools/update/firmware.pub.pem) ships with Wolfy.
The signer verifies its output against the pinned key before creating a new file.

```sh
node tools/update/firmware.js sign "$out/Wolfy.ino.bin" "$WOLFY_SIGNING_KEY" "$out/Wolfy-2.wup"
node tools/update/firmware.js verify "$out/Wolfy-2.wup"
```

Only use the application binary produced by the reviewed Nesso build.
Bootloader, partition table and merged flash images are rejected. Offline
verification authenticates the release. The device checks its own installed
version and OTA layout separately.

## Install on an authorized device

Before any device write, confirm the board identity, authorization and
private backup of the original flash. Use a stable power source. Close
serial monitors. Verify the package locally before opening a port.

1. Open Update on Wolfy and select **Start USB**. The receiver opens for up
   to two minutes. The first signed header must specify a newer release.
2. Select **Choose USB port and send** and explicitly select the Nesso.
   The device writes the inactive application slot while receiving the
   image. An interruption of five seconds after data starts aborts reception.
3. Check the version on Wolfy. Select **Install** on the device within
   30 seconds to change the boot selection. Cancel or leave the screen to
   discard the session. A disconnected browser can miss the final reply.
   Check the device before retrying.
4. After **Restart to apply**, power cycle manually. Check the build number
   in Update. A pending boot blocks further installations.

Cancellation preserves the current boot selection. It can leave partial
data in the inactive slot. The application version guard prevents replay
and downgrade through this receiver while the installed image is running.
It does not provision secure boot, burn eFuses, restrict physical access to
the ROM loader or guarantee recovery from an unbootable image. Hardware
validation of transfer, interruption, boot selection and restart is pending.

## Package and transport

All integers are unsigned 32-bit little endian. The first 64 bytes are
signed with ECDSA P-256 and SHA-256. The device pins the same uncompressed
public point as the local verifier. No package supplies its own key.

| Offset | Bytes | Field |
| --- | --- | --- |
| 0 | 20 | ASCII `WUP1:ArduinoNessoN1` and one NUL |
| 20 | 4 | Offset of the release marker in the application |
| 24 | 4 | Release number embedded in the build |
| 28 | 4 | Application size, at most 3 MiB |
| 32 | 32 | SHA-256 of the entire application |
| 64 | 64 | IEEE P1363 signature, big-endian r and s |
| 128 | variable | ESP32-C6 application with a NUL-terminated `Wolfy:Nesso-N1:build=<number>` marker |

USB CDC uses 115200 baud. Send the 128-byte header, wait for `READY`,
then send one block of up to 256 bytes per `NEXT` reply. Only the last
block may be shorter. Replies end in LF. `ERR` indicates rejection.
`CHECKED` means ESP-IDF validated the staged app and the device verified
the release marker and SHA-256 from flash. Only local confirmation can
select that image for the next boot. The receiver never writes the
bootloader or partition table.

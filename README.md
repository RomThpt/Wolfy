# Wolfy

Wolfy is an English-language multitool prototype for the Arduino Nesso N1.
It includes a launcher, a spirit level and battery readings. Remote shows
“No remote configured” and cannot transmit. Wi-Fi, Bluetooth and LoRa are
unused.

## Host checks

From the repository root, run `make check` with GNU Make and a C++17 compiler.
This checks warnings and types before running the standalone tests, including
simulated input, I²C failures and sensor timeouts.

## Compile for the Nesso N1

Use Arduino CLI 1.6.1 and a clean Arduino environment. Install the tested
versions from the default package and library indexes.

```sh
arduino-cli core update-index
arduino-cli lib update-index
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib install --no-deps Arduino_Nesso_N1@1.0.0 M5GFX@0.3.1 Arduino_BMI270_BMM150@1.2.4
arduino-cli compile -b esp32:esp32:arduino_nesso_n1 firmware/Wolfy
```

These commands compile without uploading. Keep tool installations, generated
binaries and private flash backups outside the repository.

## Hardware validation

The prototype has passed host checks and target compilation. Hardware behavior
is unmeasured. Before flashing, confirm the board and revision, obtain explicit
permission and verify a private backup against the original flash.

Follow [W01–W09 in the specification](SPEC.md#6-acceptance-checks). In particular,
check all four touch corners in landscape, key timing, wake gestures and the
backlight current. Verify that face-up acceleration is positive on Z, raising
the right edge moves the bubble right and raising the bottom edge moves it
down. These mounting assumptions need a bench check. Record the tested commit,
board revision and observations. W05 requires a verified appliance profile and
a matching transmitter implementation.

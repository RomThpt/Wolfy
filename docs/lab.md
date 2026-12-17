# Scope and Sensors

Both [native tools](../sdk/README.md) reuse the board's Ports adapter.
Opening a view leaves the inputs idle. Tap a control or select it with
KEY1 and release KEY2. Leaving or blanking stops acquisition and clears
the view. Wake never resumes a session.

## Scope

**Start** takes a pair of HAT D2 and D3 readings about every 50 ms.
The graph holds the last 64 pairs with the newest at the right. **Stop**
holds that history for inspection. Starting again clears it.

- Select **D2** or **D3** to switch channels, including after stopping.
- **Full** spans 0 to 4095 raw ADC counts. **Auto** fits the displayed
  samples to blocks of 64 counts. The two labels give the current limits.
- A dash and a gap in the trace indicate a missing or invalid sample.
  Zero is a valid reading. Delayed polls collect one new pair, so time
  spacing is approximate. Use this view for slow changes in raw readings.

## Sensors

Connect a supported Qwiic temperature module in continuous conversion mode.
Use **Addr** to select its seven-bit address. **Read** checks its identity
and polls every 1.1 seconds. **Stop** or changing the address ends the
session. Only the selected address is queried. The board's own charger
uses 0x49, so that address is excluded.

| ADD0 connection | Qwiic address |
| --- | --- |
| Ground | 0x48 |
| SDA | 0x4A |
| SCL | 0x4B |

| Sensor and register reference | ID at 0x0F | Accepted readings |
| --- | --- | --- |
| [TI TMP116](https://www.ti.com/lit/ds/symlink/tmp116.pdf) | 0x1116 | −55 to 125 °C |
| [TI TMP117](https://www.ti.com/lit/ds/symlink/tmp117.pdf) | Low 12 bits equal 0x117 | −55 to 150 °C |

Each refresh checks the ID, then bit 13 of configuration register 0x01.
**Waiting** means no new conversion is ready. Register 0x00 contains a
signed big-endian temperature in units of 1/128 °C. A failed transfer,
unknown ID or out-of-range reading clears the value and stops polling.
Reading status can clear alert flags. The only bytes sent to the sensor
select a register for reading. The tools never configure the sensor.

## Verification

Run `make check` for the host tests. Launcher registration is tracked in
[#44](https://github.com/RomThpt/Wolfy/issues/44). On the Nesso N1, check
[W02, W04, W08 and W09](../SPEC.md), compare D2 and D3 with Ports, verify
timing and trace scaling, and test identification, disconnection and
recovery with each supported sensor.

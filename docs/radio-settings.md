# Radio Settings

Open **Menu → Settings → Radio Settings**. Select **France** only when using
an authorized Nesso N1 with its suitable 868 MHz antenna in France.
The region and modem presets are saved locally. New installations start
with the region **Off**. Opening this screen starts no radio.

1. Set the same **LoRa SF** on all Chat or Mesh nodes, or the same **FSK**
   rate on both FSK peers. The presets change the next session.
2. Attach the antenna and select **Confirm ant**. This permits listening
   in FSK and LoRa Chat, subject to their own start and provisioning checks.
3. Select **Enable TX** if you intend to transmit. Open the desired tool
   and follow its activation controls. Select **TX enabled** to turn
   transmission permission off. Selecting **Antenna OK** also withdraws
   antenna confirmation and transmission permission.

Changing a preset or the region clears both confirmations. Restarting,
including after deep sleep, clears them too. Back, blanking and timeouts
end active sessions and their tool-specific confirmations. The Radio
Settings authorization stays available until revoked, changed or rebooted.
The local demos and the receive-only RSSI tool are independent of this
profile. Private keys and radio settings use separate storage from the
Library settings export.

| Mode | Transmit center frequency | Configuration |
| --- | --- | --- |
| Private LoRa Chat and Mesh | 868.3 MHz | SF7, SF8 or SF9, 125 kHz and 0 dBm conducted |
| Private GFSK | 868.3 MHz | 50 kb/s with 25 kHz deviation or 25 kb/s with 12.5 kHz deviation, 0 dBm conducted |
| Private LoRaWAN | 868.1, 868.3 or 868.5 MHz | EU868 OTAA, 125 kHz LoRa uplinks, 0 dBm conducted maximum |

## Shared airtime

**TX left** shows the portion of the 36,000 ms allowance still available.
The firmware caps combined attempts at 1% in any rolling hour. Every packet
attempt, including a failed send or a Mesh forward, reserves airtime
before the SX1262 transmit command. The estimate rounds up and adds 50 ms,
which is also part of the modem's hard transmit timeout. A blocked or failed
send produces the sending tool's failure status. If **TX left** is below
the needed reservation, wait for the counter to recover.

Wolfy counts the current ten-minute interval and six completed intervals.
Reservations age from their estimated end, with extra time for the launch.
Each reservation commits the current total to NVS before RF can start. At
boot the saved total is charged again to the first interval. It can take
70 minutes of uninterrupted uptime to recover that balance. Time spent
powered off and changes to the UTC clock do not grant airtime. A storage
error disables the profile. A whole-flash erase or rollback is outside
this protection. If migrating from a custom build that transmitted without
this counter, wait an hour after its last transmission before using TX.

## Scope and verification

Arcep's short-range device decision uses a limit of 25 mW ERP and permits
operation at a duty cycle of at most 1% in 868–868.6 MHz for non-specific
short-range devices. The EU table uses the same range and limits when
operating under the duty-cycle alternative. The conducted power settings
are software targets. Actual ERP depends on antenna gain and losses.
Verify emissions and effective power with the intended antenna and board.
[Arcep Decision 2021-1589, p. 19](https://www.arcep.fr/uploads/tx_gsavis/21-1589.pdf#page=19),
[EU Implementing Decision 2025/105, entry 48](https://eur-lex.europa.eu/eli/dec_impl/2025/105/oj/eng).

Host checks cover consent, invalid settings, persistence, failed writes,
window boundaries, navigation and demo isolation. Studio simulates the
controls and has no RF access. Physical checks include antenna switching,
occupied bandwidth and ERP, packet delivery for each preset, private
LoRaWAN activation, post-reset accounting and a failed shutdown. Record
results separately under [#8](https://github.com/RomThpt/Wolfy/issues/8).

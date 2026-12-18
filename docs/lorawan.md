# LoRaWAN battery uplink

This tool targets one private Class A network with an owner-provisioned
gateway and server. The default firmware shows **TX locked** on confirmation.
Opening the tool starts no radio. Studio simulates the steps locally.

## Operator controls

1. Attach the correct antenna. Select France, confirm the antenna and enable
   TX under [Radio Settings](radio-settings.md). Select **Ant OK** in LoRaWAN
   to check provisioning
   without starting a session. A missing, unsupported or exhausted profile
   keeps the transmitter locked.
2. Select **Join** to request one over-the-air activation (OTAA). Wait for
   **Joined**. No battery data is sent during the join.
3. Review the current battery reading. Select **Send** for one unconfirmed
   uplink on port 10. The payload is two bytes, version 1 then battery
   percentage (0–100). An unavailable reading blocks the uplink. **Sent**
   confirms local completion only. Check reception on the network server.
4. **Cancel**, Back, display loss, idle blanking or 60 seconds from antenna
   confirmation ends the session. A RadioLib call already in progress may
   finish its radio exchange. Wolfy blocks other wireless sessions and deep
   sleep until the worker has finished and the module is held in reset.
   It never schedules a second application uplink or an automatic rejoin.

## Owner provisioning

Use RadioLib 7.8.1 with debug output disabled and LoRaWAN 1.0.4 OTAA on
EU868. Configure the private network for the three mandatory 868.1, 868.3
and 868.5 MHz uplink channels, 125 kHz LoRa, and a single transmission per
uplink. Wolfy uses DR5 initially, disables ADR, and caps conducted transmit
power at 0 dBm. The modem rejects other uplink frequencies, bandwidths and
retransmissions. Join and Send each charge the shared airtime budget before
the transmit command. Other bands and ABP are unsupported.

Provision two private NVS blobs under the `wolfy-wan` namespace through
the owner's trusted provisioning process. Multi-byte integers are big
endian. Do not copy secrets into source files, command lines, Studio,
settings backups, logs or pull requests. Protect the device, flash dumps
and NVS at rest. The application does not enable flash encryption.

| Blob | Bytes | Contents in order |
| --- | --- | --- |
| `profile` | 35 | ASCII `EU1`, 8-byte JoinEUI, 8-byte DevEUI, 16-byte AppKey |
| `counts` | 13 | Same 8-byte DevEUI, next 2-byte DevNonce, last 3-byte JoinNonce |

Initialize counters only for a newly allocated device identity with the
corresponding server state. Never restore stale counters, duplicate a
profile or reset counters on an existing identity. Lost or uncertain
state requires owner recovery before further joins. No provisioning UI,
key export or automatic counter initialization is provided.

Before each join attempt Wolfy writes and reads back the next DevNonce.
An interrupted join may consume a number. The value 65535 is reserved as
exhausted. A successful activation also saves JoinNonce before allowing
an uplink. Session keys and frame counters are never restored. Each new
session uses a new join. If storage changes or a write fails, stop and
inspect provisioning. The checks cannot detect a rollback of the entire
flash image.

## Verification

Run the [host and board checks](../README.md#host-checks). Host fakes
cover malformed profiles, persistence failures, interruption, exhaustion,
user cancellation, transmission gates and payload boundaries. No network
keys or radio are required. Verify [W15 and W16](../SPEC.md) under
[#8](https://github.com/RomThpt/Wolfy/issues/8) on authorized hardware.
Check the TX lock first. Record OTAA and port 10 delivery independently
on the private server. Do not publish identifiers or keys as evidence.

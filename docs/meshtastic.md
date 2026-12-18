# Meshtastic public text

Attach the LoRa antenna. In [**Radio Settings**](radio-settings.md), select **France** and confirm the
antenna. Enable TX there if you want to send.
Open **Menu → Messages → Meshtastic** and choose **Listen**. Wolfy shows
the latest public text under **In**.
Use **More** to page through an incoming message longer than 32 characters.

Use **Phrase** to fill the draft or **Prev**, **Next**, **Add** and **Del**
to compose up to 32 characters. Choose **Send** for each transmission.
**Sent** confirms that the onboard radio completed the transmission.
**Airtime limit** means the shared budget did not have room for the packet.

Messages on this channel are public. Anyone with the published default
key can read or forge them. Use a nearby Meshtastic radio configured for
**EU_868**, **LONG_FAST**, frequency slot **1** (869.525 MHz), and the
standard **LongFast** channel with the default public key (`AQ==`) and
AES-CTR. Wolfy uses 250 kHz bandwidth, SF11, CR 4/5, sync word `0x2b`, a
16-symbol preamble, explicit LoRa headers, CRC and 0 dBm conducted output. Incoming UTF-8
characters outside the device's printable ASCII display render as `?`.

Wolfy sends only channel broadcast text with zero hops, a session-local
sender ID and no acknowledgment or MQTT permission request. It discards
other application ports and private destinations. The session ends on
**Stop**, **Back**, display blanking, radio failure or at 60 seconds.
The inbox and draft live in RAM and clear when the session ends. Opening
the app starts with the radio off. Studio uses simulated traffic locally.

## Verification

The host fixture uses Meshtastic Python 2.7.11's `Data` serialization and
OpenSSL AES-128-CTR. Tests check Wolfy's outgoing frame byte for byte,
decode a separately serialized relayed broadcast, and exercise bounds,
public-channel filtering and session teardown.

Physical checks remain pending under [issue #8](https://github.com/RomThpt/Wolfy/issues/8).
With authorization to transmit, use a configured Meshtastic peer to
receive one Wolfy message and send a broadcast back. Check **Stop** and
blanking during a session, and confirm the next radio opens only after
shutdown. Verify that opening **Meshtastic**, choosing **Listen**, editing
and receiving emit no Wolfy packets.

- [Meshtastic region and modem settings](https://meshtastic.org/docs/overview/radio-settings/)
- [Meshtastic on-air framing](https://github.com/meshtastic/firmware/blob/develop/src/mesh/RadioLibInterface.h)
- [Meshtastic packet header](https://github.com/meshtastic/firmware/blob/develop/src/mesh/RadioInterface.h)
- [Meshtastic channel key and encryption](https://github.com/meshtastic/meshtastic-sdk/blob/main/docs/protocol.md#9-channel-encryption-aes-ctr)
- [Meshtastic `Data` schema](https://github.com/meshtastic/protobufs/blob/master/meshtastic/mesh.proto)

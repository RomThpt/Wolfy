# Wolfy Mesh

Mesh relays short, addressed messages between two owned Nesso N1
endpoints using up to two trusted relay boards. The default firmware
offers an offline demo and keeps live Mesh locked.

## Try the demo

1. Go to page seven and open **Mesh**. Select **Demo**.
2. Select **Phrase** to cycle the draft, then select **Send**. The screen
   shows **Demo: A > relay > B** and the message received at B.
3. Select **Stop** to clear the draft and inbox. Back, blanking and the
   60-second timeout also clear them.

The board generates temporary keys and runs the sender, relay and
recipient in memory with the radio off. Studio simulates the same
controls and delivery result.

## Set up an owned network

Use the reviewed EU868 configuration and confirmed Nesso N1 hardware
with suitable antennas. Enable `WOLFY_MESH_EU868_VERIFIED=1` in the
reviewed firmware build. Mesh and direct LoRa Chat have separate build
flags. Mesh uses the [same radio settings as LoRa Chat](chat.md#owned-pair)
with a fixed 82-byte frame.

Provision the two endpoints with the same pair key and counter records
described in [LoRa Chat provisioning](chat.md#private-provisioning).
Mesh and direct Chat share the `wolfy-chat` endpoint counters. Keep the
pair key on the two endpoints and provision a different, fresh random
32-byte Mesh key on the endpoints and authorized relays.

Use the owner's private provisioning process to write a 41-byte
`route` blob in the `wolfy-mesh` NVS namespace on every node. Encode
the same two endpoint IDs in the same order on every node.

| Offset | Bytes | Contents |
| --- | --- | --- |
| 0 | 1 | Role, 1 for endpoint or 2 for relay |
| 1 | 4 | First endpoint ID, little-endian |
| 5 | 4 | Second endpoint ID, little-endian |
| 9 | 32 | Shared Mesh key |

On each relay, provision a 24-byte `seen` blob in the same namespace.
Its first eight bytes contain the two endpoint IDs in the route order.
The next two eight-byte little-endian fields hold the last forwarded
sequence in each direction, first to second and second to first.
Initialize those fields to zero when provisioning a new pair and
new keys. If a node loses its state, provision fresh keys and state
for the group. Keep keys, NVS and device backups private.

## Start a session

Attach the antenna, select **Ant OK**, then select **Start** on an
endpoint or **Relay** on a provisioned relay. The second action opens the
radio session. At an endpoint, choose one of the preset phrases and
select **Send**. **Sent** confirms the local operation. Check the
other endpoint's inbox for delivery.

The endpoint encrypts the text. A Mesh HMAC covers the addressed packet
and its remaining relay budget. Each authorized relay accepts newer
sequences for its configured pair, saves the sequence and decrements the
budget before forwarding. Stored sequence checks reject duplicates and
older messages. The relay holds the Mesh key and can authenticate or
modify forwarding envelopes. The endpoint AES key protects the text.

Each node allows one transmit attempt per 60 seconds in Mesh, including
across re-entry while powered. Stop, Back, blanking, a failed operation
or 60 seconds from antenna confirmation ends the session. A synchronous
transmission already in progress can finish before the next input poll.
Wireless controls remain locked during radio shutdown retries.

## Verify

Use the [project checks](../README.md#host-checks) and W16 and W28 in
the [specification](../SPEC.md). The host Mesh test covers three-node
delivery, two-relay limits, duplicate suppression across a simulated
reboot, storage failure, cancellation and radio exclusivity. With
Mbed TLS installed, run the focused test with the real AES-GCM and HMAC
implementations.

```sh
c++ -std=c++17 -DWOLFY_MESH_MBEDTLS -Ifirmware/Wolfy \
  tests/mesh.cpp -lmbedcrypto -o /tmp/wolfy-mesh-test
/tmp/wolfy-mesh-test
```

Actual links, airtime, persistence across power loss and radio
shutdown remain board checks under [#8](https://github.com/RomThpt/Wolfy/issues/8).

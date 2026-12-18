# Wolfy Mesh

Mesh relays short, addressed messages between two owned Nesso N1
endpoints using up to two trusted relay boards. The default firmware
offers an offline demo and keeps live Mesh locked.

## Try the demo

1. Open **Menu → Settings → Developer → Mesh demo**. Select **Start demo**.
2. Select **Phrase** to cycle the draft, then select **Send**. The screen
   shows **Demo: A > relay > B** and the message received at B.
3. Select **Stop** to clear the draft and inbox. Back, blanking and the
   60-second timeout also clear them.

The board generates temporary keys and runs the sender, relay and
recipient in memory with the radio off. Studio simulates the same
controls and delivery result.

## Set up an owned network

Use confirmed Nesso N1 hardware with suitable antennas. Select France,
confirm the antenna and enable TX in [Radio Settings](radio-settings.md)
on every participant. Mesh uses the [same radio settings as LoRa Chat](chat.md#owned-pair)
with a fixed 82-byte frame.

Use [Radio Pair](pair.md) to provision both endpoints and the authorized
relays in one USB session. Chat and Mesh share the endpoint counters.
The two endpoints receive the pair key and the separate Mesh group key.
Relays receive only the group key. Pair the whole group again with fresh
keys if any node loses state or if you change the membership.

## Start a session

Attach the antenna and open **Menu → Messages → Mesh**. Select **Ant OK**,
then **Start** on an endpoint or **Relay** on a provisioned relay.
This opens the radio session. At an endpoint, choose a preset phrase and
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

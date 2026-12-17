# Thread

Use the **Home** tool to read one test light and one sensor on a Thread
endpoint you own. A Mac runs the USB bridge and sends IPv6 CoAP requests
through your Thread Border Router. The Nesso N1 uses its existing USB
controls and keeps its radios off.

## Set up the mesh and Mac

1. Use a Thread mesh you administer, with one commissioned endpoint and
   an operational border router. Connect the Mac to the router's trusted
   Ethernet or Wi-Fi network. The endpoint must provide the CoAP resource
   described below. Keep this resource on an isolated test network, since
   the bridge uses plain CoAP over UDP without endpoint authentication.
2. Obtain the mesh's Off-Mesh Routable (OMR) ULA /64 and the endpoint's
   unicast address in that prefix. On an OpenThread Border Router that
   exposes the CLI, `ot-ctl br omrprefix favored` reports the favored
   OMR prefix. Obtain the router's link-local IPv6 address on the Mac's
   side of the router and the Mac's interface name.
   [OpenThread Border Router guide](https://openthread.io/codelabs/openthread-border-router)
   [OpenThread CLI reference](https://openthread.io/reference/cli/commands#br-omrprefix-favored)
3. Use `/sbin/route -n get -inet6 <endpoint>` on the Mac to verify that
   the selected OMR /64 route or endpoint host route shows that gateway
   and interface. The bridge checks this before each datagram. The route
   must already exist on the Mac.
   [macOS route manual](https://github.com/apple-oss-distributions/network_cmds/blob/main/route.tproj/route.8)
4. With Python 3.10 or later, save a private JSON file such as
   `~/.config/wolfy/thread.json`. Replace the example addresses, interface
   and path. Set permissions to `0600` and keep the file outside the repository.

```json
{
  "profile": "thread",
  "omr_prefix": "fd42:71:10:2::/64",
  "endpoint": "fd42:71:10:2::13",
  "border_router": "fe80::a",
  "interface": "en0",
  "port": 5683,
  "path": "/test/lamp"
}
```

Attach the Nesso N1 by USB and stop other tools using its serial port.
Substitute your actual port and run the bridge. Open **Home** and select
**Read**. The first line shows **Thread** and the reported light state.

```sh
python3 -B tools/home/bridge.py --config ~/.config/wolfy/thread.json --port /dev/cu.usbmodemEXAMPLE
```

## Endpoint contract

Provide one CoAP resource at the configured path. Its path may have up
to four segments of one to twelve ASCII letters, digits, underscores
or hyphens. The default destination port is 5683.

| Request | Immediate response |
| --- | --- |
| GET with Accept 50 | 2.05 Content, Content-Format 50, UTF-8 JSON such as `{"lamp":"OFF","sensor":"22 C"}` |
| PUT with Content-Format 50 and `{"lamp":"ON"}` or `{"lamp":"OFF"}` | 2.04 Changed, empty payload |

Reply with a piggybacked ACK that echoes the request message ID and
token. The bridge accepts up to 512 response bytes per datagram.
Report lamp state as `ON` or `OFF` and provide any sensor reading as a
string of one to sixteen printable ASCII characters. A missing or
unavailable reading shows N/A or NA. Keep the lamp command idempotent.
[RFC 7252](https://www.rfc-editor.org/rfc/rfc7252.html)

## Availability and cancellation

A missing or mismatched route, timed-out endpoint or invalid CoAP
response shows N/A and disables On and Off. Select **Read** after
restoring the route or endpoint. After a successful write reply,
the bridge issues a new GET and shows the state the endpoint reports.
A disagreement displays **Not confirmed**.

Cancel, Back and blanking end the wait on Wolfy and discard a late
reply. A PUT already sent may still take effect. The bridge sends each
request once and limits the response wait to 1.5 seconds per datagram.
Press Ctrl-C to stop the bridge and release the serial port.
See [Home controls](home.md#results-and-cancellation).

## Verification

`python3 -B -m unittest discover -s tools/home` exercises the bridge
against a fake CoAP endpoint on IPv6 loopback, with mocked macOS routes
and simulated interruption and timeout. Studio shows the simulated Home
controls. Verify USB, actual border routing, the physical endpoint and
blank/wake behavior separately under [#8](https://github.com/RomThpt/Wolfy/issues/8).

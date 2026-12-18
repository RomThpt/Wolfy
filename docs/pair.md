# Radio Pair

Use **Menu → Settings → Radio Pair** on each owned Wolfy and the local
Python 3 tool on a trusted Mac. Pairing needs two connected Nesso N1 boards.
Mesh can also include one or two owned relay boards in the same session. With one
board, you can still remove its pairing, use the LoRa Chat and Mesh
demos, and change settings in the other radio tools.

## Pair or replace a group

1. Connect the boards by USB. Use `ls /dev/cu.usbmodem*` to find the
   serial paths. Connect one board at a time to identify its path, then
   connect the entire group and close any other serial terminal.
2. Open **Radio Pair** and select **USB** on each board. Run one of these
   commands from the Wolfy checkout with your serial paths.

   ```sh
   python3 tools/pair/pair.py chat /dev/cu.usbmodem101 /dev/cu.usbmodem102
   python3 tools/pair/pair.py mesh /dev/cu.usbmodem101 /dev/cu.usbmodem102 /dev/cu.usbmodem103
   ```

   The first two ports are endpoint A and endpoint B. For Mesh, list up
   to two relay ports after the endpoints.
3. Check that the question on each screen matches the role you intended,
   then select **Confirm** on every board. Pairing replaces any previous
   Chat and Mesh configuration on those boards. The tool waits for every
   confirmation before sending the write requests. Check for **Pairing
   saved** on each Wolfy and a saved message for each board on the Mac.
4. Use the [LoRa Chat](chat.md#owned-pair) or [Mesh](mesh.md#start-a-session)
   controls to start a radio session when authorized. Pairing keeps the
   radio off and requires no transmission-enabled build.

Use **Cancel** or Back to leave a pending session. The board session
keeps the display awake and expires 90 seconds after selecting **USB**.
Leaving the tool or losing the display discards pending data. If a board disconnects, a write fails, or a save
receipt is missing, cancel pending sessions and pair the whole group again.
Writes happen on each board separately. After a partial save, boards
may hold different keys until the next complete pairing.

## Remove a pairing

Open **Radio Pair**, select **Remove** and check **Remove Chat and
Mesh?**. Select **Confirm** to remove the local pair, Mesh route and
replay state. USB is optional. Repeat on each board you want to
unpair. To exclude a lost board from a group, pair the remaining
endpoints and authorized relays with fresh keys. Include a replacement
endpoint if needed.

## Keys and replay state

The Mac generates fresh peer IDs and an AES-256 pair key in memory
for each invocation. Mesh gets an independent random group key.
Relays receive the group key and peer IDs. Only the two endpoints
receive the pair key. Pairing sends secrets over the local USB cable
and displays only the roles and operation status. Keep the Mac, USB
connection, boards and flash dumps private.

Every board issues a fresh challenge for a single transfer and
requires local confirmation before it accepts the Mac's write request.
The Mac has no key file, export or restore command. A captured request
is rejected in a later session, and the board rejects any key matching
an installed Chat or Mesh key. Fresh pairing starts new counters in
the existing Chat and Mesh NVS formats. The endpoint counters are
shared by Chat and Mesh.

Settings backups exclude pairing state. Keep whole-flash backups
private. Flash is unencrypted in the default build and erased NVS
values may still exist in flash until overwritten by the storage
system. A full-flash rollback can restore old keys and counters.
After restoring a dump, losing radio state or changing group
membership, pair the whole group again before using live radio.

## Verify

`make check` exercises the USB protocol, navigation, cancellation,
replacement, storage errors and counter preservation. Run
`python3 -B -m unittest discover -s tools/pair` for the Mac tool and
simulated USB peers. The Studio preview simulates the controls locally.
On-board USB enumeration, real confirmation and removal, persistence
across a power cycle and live radio delivery are tracked in
[#8](https://github.com/RomThpt/Wolfy/issues/8).

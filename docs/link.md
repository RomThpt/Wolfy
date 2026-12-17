# Wolfy Link

Use a phone with Wi-Fi and a modern browser to check the Nesso N1 battery
and trigger an alert. The page runs on the board without internet access,
a cloud account or an installed app.

1. Open **Nearby** and tap **Wi-Fi**. The board needs a valid charge reading.
2. Join **Wolfy** using the temporary password on the display. Stay connected
   if the phone reports no internet. Only one client can connect at a time.
3. Open `http://192.168.4.1` in the browser. The charge reading refreshes
   every two seconds. **Offline** clears the reading and disables the button.
4. Tap **Find Wolfy**. Look for **Here I am!** for about 1.2 seconds. A short
   chirp follows the saved sound and volume settings. **Request sent** means
   the board queued the alert. A session ending before delivery cancels it.

## Session limits

The board creates a WPA2 access point with a fresh password in RAM.
Anyone who joins it can load the page. HTTP has no separate encryption.
Keep the password private. The page uses a new token per session for
status and Find. Find accepts at most one request every two seconds.

Choose **Stop** or leave Nearby to end sharing. Switching modes, losing
the charge reading, screen blanking or reaching two minutes also ends it.
Phone activity never extends these limits. If the phone remembers an old
password, forget that network, join again and reload the page.

## Verification

Studio simulates the alert on the third Wi-Fi tick with Play or Step.
It starts no network and plays no sound. Host tests use a fake radio and
browser responses. See [the project checks](../README.md#host-checks).

For [W14, W16 and W19](../SPEC.md), verify the actual charge, mute, alert
and stop conditions on a phone and board. Check that the old page cannot
trigger a new session, and switching to BLE or Themes leaves no previous
connection active. Hardware validation remains under
[#8](https://github.com/RomThpt/Wolfy/issues/8).

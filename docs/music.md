# Music

Open **Music** on page five of the default launcher. The Nesso N1 uses
its built-in buzzer. No cable, network or accessory is needed. A fresh
setup is muted. To hear notes, open **Controls → Setup** and cycle
**Muted** to Low, Medium or High.

1. Select any of the eight beats, reading left to right across each row.
   Each selection advances from Rest through C5, D5, E5, F5, G5, A5,
   B5 and C6, then returns to Rest. Try C5, E5, G5 and C6 on the first row.
2. Select **−10** or **+10** to change the tempo from 120 beats per minute.
   The range is 60 to 180 BPM.
3. Choose **Play** after setting at least one note. An underline follows all
   eight beats, including rests. Notes leave a short gap before the next
   beat. Editing resumes after the last beat or when you choose **Stop**.

Tap the controls or use KEY1 to move through the eight beats, Play,
−10 and +10. A short KEY2 press activates the highlighted control.
Back, a long KEY2 press or loss of the display stops playback. Waking
never starts playback. The melody and tempo survive leaving Music and
screen blanking in RAM. Restarting or entering deep sleep clears them.

If the buzzer driver reports a failure during playback, **No buzzer**
appears and playback stops. Play retries. The display cannot confirm
audibility or pitch. These require a physical [board check](../SPEC.md#6-acceptance-checks).

The [offline Studio preview](../tools/theme/index.html) uses the same
beat controls. It stays silent even if simulated sound is enabled.
Use the timeline's Play or Step if animation is paused. The browser
keeps its own draft in memory and never transfers it to the board.

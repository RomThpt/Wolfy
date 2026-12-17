# Companion progression

The companion keeps its progress between views. These are prototype choices
for [issue #37](https://github.com/RomThpt/Wolfy/issues/37). [Controls](../README.md#customize-controls)
shares the companion mute switch and sets the buzzer level. The companion
title shows progress. Successful Level zeroing and committed theme installs
award five XP each, including an installation whose browser reply was lost.
Focus, Win and Miss are available to apps that report those outcomes.

| Accepted event | XP | Mood | Animation |
| --- | ---: | --- | --- |
| Pet or Howl | 1 | Happy | Happy or howl |
| Twist, shake or flip | 1 | Playful | Run, sparks or turn |
| Tool, Focus, Win or Theme | 5 | Proud | Check, hourglass, crown or brush |
| Miss | 0 | Shy | Droplet |

Wolfy starts calm at level 1. Each of the nine positive events unlocks one
badge on its first occurrence. Every 25 XP adds a level, up to 99 at 2,450 XP.
XP stops at 2,474. A meteor follows a reaction that crosses a multiple of
100 XP. Leaving the view cancels animations and feedback. After 12 idle
seconds the mascot dozes. After 18 seconds a moving night sky appears
inside the mascot tile. Charging and low charge still take priority. Controls
stay visible until the configured timeout. Saver blanks before the night sky. All new effects use
the current WFY1 theme's sprites and colors.

## Integration

- Use the existing Pet, Howl and twist methods. Only accepted actions earn
  XP. In the companion view, feed fresh 25 Hz readings in g to
  `companion.acceleration(now, x, y, z)`. Call `companion.accelLost()` on
  errors. A shake needs two peaks above 1.8 g within half a second, each
  preceded by a resting sample. A flip goes from face up to two face-down
  samples within 1.2 seconds. Verify the Z axis, gesture thresholds and
  simultaneous gyroscope operation on hardware.
- Send `companion.event(now, LifeEvent::Win)` once per win, or the matching
  Tool, Focus, Theme or Miss result. Ignore cancellations, navigation and
  repeated polls of a result. Only the latest off-screen reaction plays on
  return. Waking clears it. Tool reactions are silent.
- Call `companion.life().load(prefs)` once at startup and
  `companion.life().save(now, prefs)` every loop, including while blank.
  Pass an unopened Preferences object. The first change starts a five-second
  batch. Attempts are at least 60 seconds apart per boot, including retries.
  Unsaved changes can be lost on power failure. The versioned integer at
  `wolfy/life1` is separate from sound and the theme slots. Unrecognized
  records remain untouched.
- Include `LifeView.h` and use `ui::lifeTitle(canvas, companion)` for the
  companion title. Repaint on a change to `life().failed()` so a failed
  write shows “Unsaved” until recovery.

Run `make check` for the host tests. Use
[W04, W08, W10, W11 and W17](../SPEC.md) for board validation. Also check
a successful save followed by offline restart and an immediate exit during
each reaction.

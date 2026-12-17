# Focus, Motion and Games

These offline tools implement the [native app SDK](../sdk/README.md).
Use KEY1 to select a control and release KEY2 to activate it, or tap the
same control. Back, display loss and blanking discard each app's state,
including paused sessions and timer settings. Reopening starts nothing.

## Focus

**Mode** cycles through Pomodoro, Timer and Stopwatch while stopped or
paused. Switching modes discards elapsed time. Start, pause and resume with
the top button. **Reset** cancels the session. A dash marks an inactive
control.

- Pomodoro offers a five-minute break after 25 minutes of work. Choose
  **Break** to begin it, then **Work** to start a new session.
- Timer starts at five minutes. Adjust by one minute at a time from 1 to 99
  before starting or after resetting.
- Stopwatch counts whole seconds up to 99 hours, 59 minutes and 59 seconds.

Completing work or a timer earns one [Focus event](life.md). Breaks,
stopwatch use and cancellations earn none.

## Motion

**Start** estimates steps from acceleration peaks. **Stop** keeps the
count until **Clear** or exit. The view shows acceleration magnitude in g
and a rough Still or Moving estimate. **No IMU** means readings are missing.
The thresholds need testing on the board. Shaking can count as walking.

## Games

Choose **Net** or **Echo**, then **Start**. Tilt left or right from level,
returning to level between moves. The Left and Right buttons also work
without a sensor. Stop cancels the round.

- In Moon Net, move the basket across three lanes to catch four falling
  moons. Each falls for 2.5 seconds. Missing one ends the round.
- In Echo Pass, memorize four arrows in three seconds. Repeat them in order
  within 15 seconds. A wrong move or timeout ends the round.

Each completed round emits one Win or Miss event.

## Integration and checks

The display stays awake during timing, tracking and play. The
[application](../firmware/Wolfy/Application.h) shares the accelerometer
with Level. Readings expire after 100 ms. Stopping a session releases
the sensor and retries failed shutdowns. Completion discards held
activation and sends each outcome to the companion once.

Run `make check` for model and view tests. The
[board checks](../SPEC.md) include W02, W04, W08 and W09. Verify both
input paths, motion direction and thresholds, sleep and wake, and
repeated entry and exit on hardware.

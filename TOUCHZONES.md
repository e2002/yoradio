# Touch Zones

yoRadio uses **tap zones** and a **long tap** on touchscreens (`XPT2046` or `GT911`). There are no swipe gestures.

All zone boundaries are normalized to the current display width `W` and height `H`, so they work on any screen resolution. Coordinates are measured from the top-left corner `(0, 0)`.

- **Tap**: release before `BTN_PRESS_TICKS * 2` (default `1000 ms`); touches shorter than `20 ms` are ignored.
- **Long tap**: hold for at least `BTN_PRESS_TICKS * 2` (default `1000 ms`) to switch between the player and playlist screens.
- On screens other than `PLAYER` and `STATIONS`, a tap acts as the center/select button (`EVT_BTNCENTER`).

## Player Screen (`PLAYER`)

```text
+--------------------------------------------------+  y = 0%
|                                                  |
|                     PLAYLIST                     |
|                                                  |
+------------------+-----------------+-------------+  y = 36%
|                  |                 |             |
|       PREV       |   PLAY/STOP     |    NEXT     |
|                  |                 |             |
+------------------+-----------------+-------------+  y = 74%
|                          |                       |
|          VOL-            |         VOL+          |
|                          |                       |
+--------------------------+-----------------------+  y = 100%
x = 0%                     |                       x = 100%
                           | x = 29%      x = 75%
                      x = 52% (bottom)
```

| Zone | X range | Y range | Action |
|---|---|---|---|
| `PLAYLIST` | `0%..100%` | `< 36%` | Open the station/playlist screen |
| `PREV` | `< 29%` | `36%..< 74%` | Previous station / track |
| `PLAY/STOP` | `29%..< 75%` | `36%..< 74%` | Toggle play / stop |
| `NEXT` | `>= 75%` | `36%..< 74%` | Next station / track |
| `VOL-` | `< 52%` | `>= 74%` | Volume down |
| `VOL+` | `>= 52%` | `>= 74%` | Volume up |

## Playlist Screen (`STATIONS`)

```text
+-------------------------------------+----------------+  y = 0%
|                                     |                |
|                                     |       UP       |
|                                     |                |
|                                     +----------------+  y = 35%
|                                     |                |
|              CANCEL                 |     SELECT     |
|                                     |                |
|            (x < 65%)                +----------------+  y = 69%
|                                     |                |
|                                     |      DOWN      |
|                                     |                |
+-------------------------------------+----------------+  y = 100%
x = 0%                          x = 65%          x = 100%
```

| Zone | X range | Y range | Action |
|---|---|---|---|
| `CANCEL` | `< 65%` | `0%..100%` | Return to the player screen |
| `UP` | `>= 65%` | `< 35%` | Move playlist selection up |
| `SELECT` | `>= 65%` | `35%..< 69%` | Close playlist and play the selected item |
| `DOWN` | `>= 65%` | `>= 69%` | Move playlist selection down |

## Implementation

Zone geometry and actions are implemented in `src/core/touchscreen.cpp`:

- `playerZone()` — player screen boundaries;
- `playlistZone()` — playlist screen boundaries;
- `_handleTap()` — tap actions;
- `loop()` — tap/long-tap timing and `PLAYER` ↔ `STATIONS` switching.

Related settings: `TS_MODEL`, `TS_ROTATE_90` (GT911), `TS_X_MIN/TS_X_MAX/TS_Y_MIN/TS_Y_MAX` (XPT2046 calibration), and the `fliptouch` web setting.

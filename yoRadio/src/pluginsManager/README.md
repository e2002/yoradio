# Plugin system

A plugin is a global singleton derived from `Plugin`. Arduino compiles all
`.cpp` files under `src/`, so a plugin placed in
`src/plugins/<MyPlugin>/` is picked up automatically — you do **not** need to
include its header from `myoptions.h`.

The `examples/plugins/HelloPlugin/` folder contains a ready-to-copy template;
copy its files into `src/plugins/HelloPlugin/` (the include paths in the
template are already relative to `src/plugins/<Name>/`).

## Minimal plugin

`src/plugins/HelloPlugin/HelloPlugin.h`:

```cpp
#pragma once
#include "../../pluginsManager/pluginsManager.h"

class HelloPlugin : public Plugin {
 public:
  void on_setup() override;
  void on_start_play() override;
  void on_ticker() override;
};
```

`src/plugins/HelloPlugin/HelloPlugin.cpp`:

```cpp
#include "HelloPlugin.h"

void HelloPlugin::on_setup() {
  Serial.println("[HelloPlugin] setup");
}

void HelloPlugin::on_start_play() {
  Serial.println("[HelloPlugin] play");
}

void HelloPlugin::on_ticker() {
  // called once per second
}

YORADIO_REGISTER_PLUGIN(HelloPlugin);
```

`YORADIO_REGISTER_PLUGIN(HelloPlugin)` creates one global instance; `Plugin`'s
constructor registers it automatically. Calling `registerPlugin()` manually is
still supported and duplicate registration is ignored. `MAX_PLUGINS`
(default 16) can be overridden in `myoptions.h`.

## Lifecycle and hooks

| Hook | Called from | When |
|---|---|---|
| `on_setup()` | `setup()` / core 1 | Before config/display/player init |
| `on_end_setup()` | `setup()` / core 1 | At the end of setup (also in AP mode) |
| `on_connect()` | network worker | After WiFi connection (normal and SD boot path) |
| `on_start_play()` | player / core 1 | Playback starts |
| `on_stop_play()` | player / core 1 | Playback stops |
| `on_track_change()` | display / core 0 | Track title updated |
| `on_station_change()` | player / core 1 | Station changed |
| `on_display_queue(request, result)` | display / core 0 | Display queue item dequeued; set `result=false` to skip default handling |
| `on_display_player()` | display / core 0 | Player screen shown |
| `on_ticker()` | main loop / core 1 | Once per second |
| `on_btn_click(btnid)` | main loop / core 1 | Button/encoder click |

## Important notes

- Plugin callbacks are serialized by a recursive mutex, but they may still be
  invoked from different tasks (display core 0, player core 1, network worker).
  Do not block for long inside hooks: audio/UI timing depends on the loop.
- `on_display_queue` runs in the display task; keep it short and non-blocking.
- If a plugin needs persistent state updated from multiple hooks, access it
  under the manager lock (`pm.lock()` / `pm.unlock()`) or avoid cross-task
  shared mutable state.
- Plugins are destroyed automatically only if their object has automatic/static
  lifetime (global instances are intended). Destructor calls `unregisterPlugin()`.
- Keep plugin code in `.cpp` files under `src/plugins/<Name>/`; do not define
  global plugin instances in headers included from multiple translation units.

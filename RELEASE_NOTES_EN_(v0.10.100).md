# Release Notes
[Русская версия](RELEASE_NOTES_(v0.10.100).md)
Version: `0.10.100` (defined in `src/core/options.h`, `YOVERSION`); the P0/P1 sections below refer to version `0.10.100`.  

## Fixed in P0

### Web admin and playback freezes

- Removed the global `display.lock()` from file serving and the global `chunkedPathBuffer`. The playlist and other files are now served via `AsyncFileResponse` with a separate `File` per request, without blocking the display task.
- Removed blocking calls from network callbacks and settings:
  - `displayQueue`, `playerQueue`, and `nsQueue` were increased (20 / 10 / 32);
  - event/command sending was switched to non-blocking mode (`DSQ_SEND_DELAY=0`, `PLQ_SEND_DELAY=0`, `NSQ_SEND_DELAY=0`);
  - removed direct `netserver.loop()` calls from `Config::prepareForPlaying()` and `Config::setTitle()`;
  - removed `delay(100)` from the `WiFiReconnected` WiFi event callback.
- Reordered display initialization: widgets are created before `DspTask` starts, eliminating the `_pager` access race at boot.
- WebSocket:
  - incoming messages are copied into a local buffer instead of writing `data[len] = 0` into the AsyncWebSocket buffer;
  - `parseWsCommand()` limits command and value lengths to the buffer size;
  - JSON responses are escaped (`jsonEscape`) for station names, title, SSID/mDNS, SNTP, and weather data.
- `GETACTIVE` can no longer overflow `nsBuf` while assembling the group list.

### Playlists and parsers

- `parseCSV()`, `parseJSON()`, `parseSsid()`, and `parseWsCommand()` were rewritten to use safe bounded copies with destination size checks.
- `indexPlaylist()`, `loadStation()`, and `stationByNum()` use fixed-size line buffers instead of `String`/`readStringUntil()` in the hot path; added checks for file open, positions, and read lengths.
- `loadStation()` correctly handles `ls == 0`, missing index/playlist, and malformed lines, and no longer returns `true` on error.
- `playlistLength()` clamps the counter to `uint16_t`.
- `importPlaylist()`:
  - validates the **entire** uploaded file (CSV or JSON) first, and only then replaces the current playlist;
  - on error, the temporary file is removed and the old playlist is preserved;
  - JSON is converted to CSV with line-length limits and write checks.
- `/upload` handling:
  - upload state is stored per request (`_tempObject`); the static `freeSpace` was removed;
  - the old playlist and index are not deleted before the new file is validated;
  - on insufficient space or write error, HTTP `413` (`Playlist too large for SPIFFS`) or `500` is returned, and the temporary file is removed.
- `u8fix()` is protected against empty strings; fixed `Config::setStation()` (previously called `u8fix` on title instead of name).
- `initNetwork()` limits the SSID count to five entries and reads lines into a fixed buffer; `parseSsid()` validates SSID/password lengths.
- Added a `static_assert` that `config_t` fits into EEPROM; `saveValue()` validates EEPROM bounds before writing.

### SD mode and Web ↔ SD switching

- `Config::changeMode()` no longer calls `sdman.stop()` before stopping playback: mode switching goes through the player queue (`PR_CHANGEMODE`); the player stops and closes the file, then the mode is changed and SD is mounted/unmounted.
- Removed the blocking `while(display.mode() != SDCHANGE)` wait and extra `delay()` calls from mode switching.
- `initPlaylistMode()` computes playlist length after SD mount/indexing; fixed the mount-failure fallback and random station selection using the actual playlist length.
- `Player::next()/prev()` handle an empty playlist and use the correct upper bound `random(1, len + 1)`.
- SD resume position is reset when a different station is selected; the `player.sd_min` subtraction is protected against underflow.
- `SDManager::listSD()` no longer calls `player.loop()` re-entrantly.
- Fixed `_endsWith()` (it previously checked only `.mp` for `.mp3`).
- `cardPresent()` uses a fixed buffer instead of a VLA.

### OTA

- `/update` handling now uses a per-request context: `Update.begin()/write()/end()` errors no longer send duplicate responses from the upload callback; the response is generated in the `/update` POST handler. Firmware update over the web was verified (HTTP 200 → reboot → device reachable).

### Compiler warning cleanup

- Fixed all warnings in the project and bundled project libraries:
  - `Config::saveValue()` — added parentheses in the `||`/`&&` condition (`-Wparentheses`);
  - `Audio::chunkedDataTransfer()` — fixed the unused `*bytes++` expression (`-Wunused-value`);
  - `IRrecv::crudeNoiseFilter()` and `yoEncoder` ISR — volatile operations rewritten with explicit read/write (`-Wvolatile`);
  - `SDManager::cardPresent()` — `sectorSize()` is stored in `size_t` instead of truncating to `uint8_t` (`-Wtype-limits`);
  - `AudioEx.h` — suppressed ESP-IDF deprecation `#warning`s for legacy I2S/ADC APIs via `CONFIG_I2S_SUPPRESS_DEPRECATE_WARN` / `CONFIG_ADC_SUPPRESS_DEPRECATE_WARN` until migration to `i2s_std` / `adc_oneshot`.
- Building with `-Wall -Wextra` produces no warnings from project files or core headers.
- The remaining 12 warnings (`-Wvolatile`, GCC 12) come from the installed external libraries `Adafruit_GFX_Library` (`Adafruit_SPITFT.cpp`) and `Adafruit_BusIO` (`Adafruit_SPIDevice.cpp`) outside the repository; they can be eliminated by updating the libraries or patching local copies.

## Files touched in P0

- `src/core/config.h`, `src/core/config.cpp`
- `src/core/netserver.h`, `src/core/netserver.cpp`
- `src/core/player.h`, `src/core/player.cpp`
- `src/core/sdmanager.cpp`
- `src/core/display.cpp`
- `src/core/controls.cpp`
- `src/core/network.cpp`
- `src/core/telnet.cpp`
- `src/audioI2S/Audio.cpp`, `src/audioI2S/AudioEx.h`
- `src/IRremoteESP8266/IRrecv.cpp`
- `src/yoEncoder/yoEncoder.cpp`
- `RELEASE_NOTES.md`, `RELEASE_NOTES_EN.md`

Additionally in P1: `src/core/irmode.h`, `src/core/storage.h/.cpp`, `src/core/diagnostics.h/.cpp`, `src/IRremoteESP8266/IRutils_min.cpp`, `src/core/mqtt.cpp`, `src/AsyncWebServer/AsyncTCP.cpp`, `src/AsyncWebServer/WebResponses.cpp`, `src/AsyncWebServer/WebHandlers.cpp`, `src/core/sdmanager.h`, `src/core/commandhandler.h/.cpp`, `src/core/network.h`.

Plugin fix files: `src/pluginsManager/pluginsManager.h/.cpp`, `src/pluginsManager/README.md`, `src/plugins/README.md`, `examples/plugins/HelloPlugin/HelloPlugin.h/.cpp`, `src/main.cpp`.

ICY/chunked metadata fix files: `src/audioI2S/Audio.cpp`.

Wi-Fi recovery/hang fix files: `src/core/network.h`, `src/core/network.cpp`, `src/main.cpp`, `src/core/display.cpp`, `src/core/timekeeper.cpp`, `src/core/mqtt.cpp`, `src/core/config.cpp`, `src/core/audiohandlers.h`, `src/audioI2S/Audio.cpp`, `src/core/options.h`.

## P1 (2026-12-15)

### IR: two build modes

- Added `src/core/irmode.h`; `IRREMOTE_FULL` is the default (full protocol set, backwards compatible).
- For the minimal build add to `myoptions.h`:
  ```cpp
  #define IRREMOTE_MIN
  ```
  In MIN mode only `NEC + RC5 + RC6 + Sony + hash/raw (UNKNOWN)` are decoded. The set can be tuned:
  ```cpp
  #define IR_MIN_DECODE_NEC  1
  #define IR_MIN_DECODE_RC5  1
  #define IR_MIN_DECODE_RC6  1
  #define IR_MIN_DECODE_SONY 1
  #define IR_MIN_DECODE_HASH 1
  ```
- In MIN mode `IRac.cpp`, `IRsend.cpp`, `IRtext.cpp` and the heavy part of `IRutils.cpp` are excluded (only `reverseBits` remains in `IRutils_min.cpp`); unused protocols are disabled using the native IRremoteESP8266 `DECODE_*` macros.
- In MIN mode IR recording reports a local protocol name (`NEC/RC5/RC6/SONY/UNKNOWN`) without `IRtext`.

### Architecture and concurrency

- WebSocket, HTTP GET and MQTT commands are no longer executed in network callbacks: they are copied into the `CommandHandler` queue and executed in the main loop (core 1).
- Completely removed `display.lock()/unlock()` and `while(display.mode() ...) delay(...)` waits; `Telnet::printf()` uses a local buffer instead of the shared `cmBuf`.
- Recreated tasks were replaced with persistent workers:
  - `syncTask` — persistent task using `ulTaskNotifyTake`;
  - `searchWiFi` — persistent task with retry loop, no task recreation;
  - `ConnectTask` — persistent task fed by a job queue, no `vTaskDelete` during `connect()`;
  - `sdDetect` — persistent SD card detection worker.
- Added a recursive storage mutex (`src/core/storage.h/.cpp`, `StorageGuard`); guarded SPIFFS/SD operations in `Config`, `SDManager`, audio file access (I2S/VS1053), `AsyncFileResponse`, static web file serving, and upload handlers.
- Added stack diagnostics: `#define STACK_DIAG true` in `myoptions.h` logs `uxTaskGetStackHighWaterMark()` every 30 s for `loopTask`, `DspTask`, `async_tcp`, `syncTask`, `searchWiFi`, `ConnectTask`, `sdDetect`.
- Removed the extra `delay()` from the WiFi event handler; `clearspiffs` now performs cleanup and schedules reboot from the main loop.

### SD auto-switching

- Added the `sdDetect` worker (1.5 s interval): it tracks card presence transitions rather than just current presence.
- On card removal in SD mode the player stops, SD is unmounted and the device switches to Web mode (if `network.status == SDREADY`, Web mode is saved and the device reboots to connect WiFi normally).
- On card insertion in Web mode (when `SD_AUTOPLAY == true`) the card is mounted/probed and the device switches to SD mode, resuming playback if the player was playing.
- **The saved mode is preserved across reboot regardless of SD presence**:
  - `Web + SD → reboot → Web` (a card present at boot does not trigger switching; `firstRun` only records the initial state);
  - `SD + SD → reboot → SD`;
  - `SD + (no SD) → reboot → Web` (mount failure in `initPlaylistMode()` saves Web mode).
  Auto-switching only happens on subsequent card insert/eject events.

### SD progress and web seek fix

- Fixed position semantics: `sd_min` = absolute audio data start, `sd_max = sd_min + audioDataSize`, `sdpos` = current playback position (accounting for buffered data), not the file read pointer.
- Added `Audio::getPlaybackFilePos()` for both I2S and VS1053; `setSDpos()` accepts an absolute position from the slider, clamps it to `[sd_min, sd_max]`, and calls `setFilePos()`/`setResumeFilePos()` without subtracting `sd_min`.
- Fixed resume: `sdResumePos` and `_resumeFilePos` are now absolute; removed erroneous `sd_min` subtraction in `_stop()`, `_play()` and `audio_eof_stream()`.
- VS1053 `setFilePos()` now resets the input buffer; I2S `setFilePos()` clamps the upper bound.

## OTA progress on display and smooth screensaver clock

- Update progress is now shown on the display in `UPDATING` mode:
  - added `UPDATEPROGRESS` request (0…100) that renders the percentage in `_nums` under the "UPDATE" title;
  - web OTA progress is based on actually received bytes (`Content-Length`), updating the display every 2% and forcing 100% after successful `Update.end()`;
  - `ArduinoOTA` also forwards progress to the display from `onProgress`.
- Smooth clock movement in screensaver on TFT displays (`PSFBUFFER`):
  - the clock moves in a random direction and bounces off display bounds (1–2 px per step, 40 ms step by default, configurable via `SCREENSAVER_CLOCK_STEP_MS` in `myoptions.h`);
  - entering screensaver selects a random initial position and direction;
  - only the clock area is redrawn: the old position is cleared and the new one drawn without redundant clearing; existing `psFrameBuffer` is reused when available;
  - non-TFT displays keep the previous once-per-minute reposition behavior.
- Fixed screensaver clock flicker: on boards without PSRAM the clock uses a dedicated internal-RAM frame buffer, only the non-overlapping part of the old position is cleared, and the new frame is written as a whole without blanking the screen; the buffer is freed when leaving the screensaver.
- The colon separator no longer toggles on every animation frame: moving-clock redraws preserve the current dots state, while 1 Hz blinking still changes once per second on time updates.
- Removed intermediate redraws on the SCREENSAVER → PLAY transition: `PSTOP`/`PSTART` from `prepareForPlaying()` while screensaver is active update widget layout without drawing, stopping the clock animation and clearing the clock area immediately; `_swichMode(PLAYER)` restores the clock position without an intermediate `_draw()`, and the player page is rendered once.
- Fixed boot-time display: `TimeKeeper::timeTask()` fills a local `struct tm` and updates `network.timeinfo` only after a successful sync, so the clock shows `00:00` instead of `03:00` (epoch 0 in UTC+3) before NTP; SNTP startup (`config.setTimeConf()`) now happens when Wi‑Fi connects so the first request is not lost before the network is ready.

## VS1053 equalizer and volume fix

- VS1053 equalizer (`SCI_BASS`):
  - fixed neutral point: previously `bass=0` wrote +7 dB bass and `treble=0` wrote -1.5 dB because of `map` onto the asymmetric `-8..+7` range;
  - bass is now 0…+15 dB only for positive gain (the VSBE bass enhancer cannot cut bass; negative values become 0 dB);
  - treble is correctly encoded as a signed nibble `-8..+7` (1.5 dB steps) with zero staying at 0;
  - the middle control still shifts bass/treble crossover points (80 Hz / 6 kHz at neutral) with corrected ranges and neutral point; VS1053 has no separate mid band;
  - fixed signed `ST_AMPLITUDE` nibble packing without `uint8_t` overflow.
- VS1053 volume (`SCI_VOL`):
  - input 0…254 is now converted linearly in amplitude to VS1053 attenuation (0.5 dB step, `0x00` = 0 dB, `0xFE` = silence), matching the I2S `sample * vol / 256` behavior;
  - fixed balance scaling and range clamping;
  - fixed `stop_mp3client()`: it now writes `0xFEFE` (silence) instead of `0x0000` (maximum volume) while stopping.

## VU meter optimization and display lag fix

- Found VU meter bugs/bottlenecks:
  - `VuWidget::loop()` called `_draw()` on every `DspTask` tick (~10 ms), and `_draw()` fully rebuilt the whole VU canvas (52×100 pixels for ILI9341) and sent it over SPI even when the readings had not changed;
  - on VS1053, `SCI_AICTRL3` was read from the display task (`DspTask`) on every redraw, with `DREQ` wait and SPI transaction, competing with the main audio feeding loop and causing UI lag;
  - `computeVUlevel()` used a wrong VS1053 VU range (patches 2.3+ return 0…96 in 1 dB steps, high byte = left, low byte = right), lacked overflow/zero-division guards, and `get_VUlevel()` could divide by `vuThreshold == 0`;
  - `VuWidget::loop()` used `_active || !_locked` instead of `_active && !_locked`; when playing/stopped, `>=` made `measL/measR` overshoot and redraw continuously;
  - horizontal layout cleared background with `_bands.width` instead of `_bands.height`; the destructor freed `Canvas` with `free()` instead of `delete`.
- Fixes:
  - VS1053 VU sampling moved to `Player::loop()` (main loop) with `VU_SAMPLE_INTERVAL_MS` (default 50 ms); `get_VUlevel()` no longer touches SPI;
  - `VuWidget` redraw throttled by `VU_REFRESH_INTERVAL_MS` (default 30 ms, ~33 fps) and skips frames with unchanged values;
  - vertical VU (standard ILI9341/HWID28 layout) now draws incrementally directly on the display, updating only changed bar segments instead of sending a full 10 KB frame; the canvas is allocated only for horizontal layouts;
  - fixed the 0…96 range mapping, channel order, zero-division guard, smooth fading without overshoot, and horizontal clear height.
- Additional VU dynamics and smoothness:
  - the VS1053 0…96 dB VU range is mapped through a practical window `VU_MIN_DB…VU_MAX_DB` (default 75…96 dB) so the upper part of the scale drives the whole bar; `VU_MIN_DB` can be overridden in `myoptions.h` (higher = more swing, lower = calmer/wider range);
  - added needle ballistics: fast attack (`VU_ATTACK_DIV`, default 4) and smoother release (`VU_RELEASE_DIV`, default 16), with steps scaled by actual elapsed time between frames;
  - default VU redraw interval increased to 30 ms (~33 fps); with incremental drawing the load stays minimal while movement is smoother.

## ICY metadata fix in chunked streams

- Fixed `Metadata block to long! Skipping all Metadata from now on.` followed by `MP3 decode error INVALID_FRAMEHEADER/INVALID_HUFFCODES` on MP3 radio streams with ICY metadata and `Transfer-Encoding: chunked`.
- Root causes:
  - after reading the HTTP chunk size line, `chunkedDataTransfer()` did not recompute local `availableBytes`, so `readMetadata()` could read past the current chunk into the next chunk header;
  - `readMetadata()` used blocking `readBytes()` with `maxBytes - 1`, which lost alignment at metadata/chunk boundaries; metadata bytes then leaked into the MP3 decoder.
- Fixes:
  - recompute `availableBytes` after parsing the chunk size in `processWebStream()` and `processWebFile()`;
  - `readMetadata()` now reads non-blockingly, strictly within available/chunk bytes, correctly accounts for metadata length and subtracts the actual consumed bytes from `chunkSize`;
  - metadata blocks larger than the text buffer are safely discarded without disabling metadata handling or corrupting audio;
  - `_client->read() < 0` is no longer treated as a metadata length.

## Plugin system fix

- `Plugin` now auto-registers in its constructor; manual `registerPlugin()` is still supported and duplicates are ignored.
- Fixed static initialization order: the global `pm` no longer owns a `std::vector`; the registry is a function-local static (`PluginRegistry`) using a fixed array of `MAX_PLUGINS` (default 16, configurable in `myoptions.h`), with no dynamic heap allocation.
- Removed `__attribute__((weak))` from virtual methods, removed the unused `requestParams_t *request` field, added `<utility>`.
- Plugin callbacks are serialized by a recursive mutex (`pm.lock()/unlock()`) so different tasks cannot invoke a plugin concurrently.
- The `Plugin` destructor automatically unregisters the plugin.
- Fixed lifecycle: `on_end_setup()` is called on the early AP-mode return as well; `on_connect()` is called after WiFi connects in SD mode too.
- Added the `examples/plugins/HelloPlugin/` template and updated `src/pluginsManager/README.md` and `src/plugins/README.md` (proper `.h` + `.cpp` layout, automatic Arduino compilation, callback contexts, `YORADIO_REGISTER_PLUGIN`).

## I2S/VS1053 audio pipeline fixes and DREQ timeout

- I2S (`src/audioI2S/Audio.cpp`) and VS1053 (`src/audioVS1053/audioVS1053Ex.cpp`):
  - fixed stream buffer operations, HTTP header and chunked-encoding parsing, URL parsing, and potential out-of-bounds reads;
  - reconnects the stream when no data arrives while the buffer is nearly empty (`AUDIO_STREAM_STALL_TIMEOUT_MS`), and bounds header/chunk-size parsing with timeouts;
  - fixed playlist buffer and connection-parameter lifecycle bugs.
- VS1053:
  - added a `DREQ` wait timeout (`VS1053_DREQ_TIMEOUT_MS`, default 100 ms);
  - on a stuck DREQ the firmware prints `##[ERROR]# VS1053 DREQ timeout ...`, and `begin/loadUserCode/stopSong/sdi_send_fillers` and register access abort cleanly instead of hanging forever.

## Touch zones without swipes

- Removed swipe handling and direction detection; a short tap is detected by touch coordinates.
- `PLAYER` (per `touchzone.png`): top strip — `PLAYLIST` (`STATIONS`), middle — `PREV` / `PLAY-STOP` / `NEXT`, bottom — `VOL-` / `VOL+`.
- `STATIONS` (per `touchzone_playlist.png`): left area — `CANCEL` (`PLAYER`), right column — `UP` / `SELECT` / `DOWN`; `SELECT` starts the selected item and returns to `PLAYER`.
- Long tap is preserved: toggles `PLAYER ↔ STATIONS`; in `SCREENSAVER`/`SCREENBLANK`/`VOL` modes a tap returns to `PLAYER`.
- See `TOUCHZONES.md` for details.

## Screensaver clock speed and trajectory settings

- Added `screensaverClockSpeed` to `config_t` (`uint8_t`, 1..10, default `SCREENSAVER_CLOCK_SPEED=5`), bumped `CONFIG_VERSION` to 6, added migration from older versions and reset in `reset system → screen`.
- Added a `clock speed` slider (1..10) to the web UI (`screen → screensaver`), wired through the `screensaverclockspeed` WS command; `GETSCREEN` returns `scrspd`.
- Speed is normalized by the display diagonal: value 5 on 320×240 matches the previous 1–2 px per 40 ms step, while relative on-screen speed stays consistent at other resolutions. Q8 fixed-point scaling provides smooth sub-pixel movement.
- Added a small random deflection of 1–5° at wall bounces (`SCREENSAVER_CLOCK_BOUNCE_JITTER_DEG`), preserving speed magnitude and a minimum component on both axes; trajectories no longer repeat identically.
- Speed changes apply immediately, including while the screensaver is active.
- Added helper assets for viewing all 256 GLCD glyphs: `fonts/glcdfont_table.html`, `fonts/glcdfont_table.png`, `fonts/make_font_table.py`.

## ST7796: init, power, backlight and smoother screensaver animation

- Updated ST7796 initialization to the standard TFT_eSPI sequence: added `E8`, `C1`, `C2`, gamma tables, correct VCOM `0x18`, and proper unlock/lock order for extended commands; removed the duplicate `SWRESET`.
- Fixed `sleep`/`wake` command order (`DISPOFF → SLPIN`, `SLPOUT → DISPON`) and added real panel-state tracking (`_dspAwake`): previously `wake()` with 300 ms delays was sent on every station start and every return to `PLAYER`, even when the panel was already on.
- Moved backlight PWM frequency to `BACKLIGHT_PWM_FREQ` (default 20 kHz, LEDC on core 3.x) instead of the default ~1 kHz; ST7796 SPI clock is configurable via `ST7796_SPI_FREQ` (default 40 MHz).
- Sped up ST7796 address-window setup: `CASET/PASET` coordinates are sent in one `writeBytes(...,4)` call instead of four separate 16-bit transfers.
- Eliminated screensaver clock movement flicker:
  - moving the clock no longer clears and re-renders the whole clock buffer on every step — the window position changes and the ready frame is sent directly;
  - `psFrameBuffer` now has fast RAM fill/line operations and fallback banded allocation in 16-row strips when the heap is fragmented (with a Serial warning if allocation completely fails);
  - the animation period adapts to actual SPI transfer time (`SCREENSAVER_CLOCK_FRAME_GUARD`, default 4×), while displacement is scaled by actual elapsed time so movement speed is preserved;
  - this reduces `DspTask`/SPI load and flicker/tearing while the clock moves.
- Fixed GT911 touchscreen handling (`TAMC_GT911`): `setResolution()` now stores `width/height` (previously they stayed 0 after the `0,0` constructor, so rotation coordinate conversion produced wrong `x/y` and taps missed their zones).

## Encoder and button noise filtering

- Encoder (`src/yoEncoder`):
  - added time-based software debounce (`ENC_DEBOUNCE_MS`, default 3 ms): short A/B bounce edges no longer count as steps while the Gray-code state chain is still tracked correctly;
  - initial A/B state is sampled in `begin()` before attaching interrupts, preventing a false step on the first edge;
  - acceleration start cutoff reduced from 200 to 80 ms (`ENC_ACCEL_CUTOFF_MS`): normal measured rotation is now 1:1, acceleration only kicks in when spinning fast. For strictly one step per click, set `encoder acceleration` to `0` in the web UI;
  - `encoder acceleration` remains configurable from the web UI.
- Buttons (`OneButton`):
  - added `BTN_DEBOUNCE_TICKS` (default 60 ms) and applied it to all buttons via `setDebounceTicks()`; can be raised to 80–100 ms for noisy wiring.

## MP3 stream recovery after decode errors

- Root cause of the burst of `INVALID_HUFFCODES` / `INVALID_FRAMEHEADER` errors after long playback: after a glitch or an embedded ID3 tag at a track boundary the stream lost sync, while the old resync loop could keep scanning garbage and never recover until a manual Stop/Play.
- `Audio::sendBytes()` now skips embedded ID3v2 tags by their declared size (including tags between tracks in playlist-based streams) instead of feeding them to the MP3 decoder.
- Added automatic stream reconnect after a burst of decode errors:
  - `AUDIO_DECODE_ERROR_RECONNECT_COUNT` (8 errors by default);
  - `AUDIO_DECODE_ERROR_RECONNECT_WINDOW_MS` (4000 ms window);
  - `AUDIO_DECODE_ERROR_RECONNECT_COOLDOWN_MS` (10000 ms between auto-reconnects).
- Fixed a potential buffer overrun in `latinToUTF8()` when converting long Latin-1 ICY metadata strings.

## JC4827W543C (ESP32-S3, NV3041A QSPI, GT911)

### Display module `DSP_NV3041A`
- Added `DSP_NV3041A` (ID 29), `src/displays/displayNV3041A.{h,cpp}`, and `conf/displayNV3041Aconf.h` for 480×272 (`TIME_SIZE=52`, `PSFBUFFER`; boot/AP/PLAYER/playlist/VU/clock layout fits 272 px height).
- QSPI pin defaults are in `options.h` (`QSPI_CS/SCK/D0..D3`, `QSPI_SPI_HOST`, `QSPI_FREQ=32 MHz`) and can be overridden per HWID/`myoptions.h`; the SPI host is explicit (`SPI2_HOST`/`SPI3_HOST`) with a target-aware default.
- Default colour inversion matches the Arduino_GFX IPS demo (`invertDisplay(!config.store.invertdisplay)`); landscape 0/180 rotation via `flipscreen`; sleep/wake via `DISPOFF/SLPIN` and `SLPOUT/DISPON`.

## Display font codepages / own 5x7 renderer

- Added a project-owned 5x7 GLCD font renderer (`src/displays/tools/yofont.{h,cpp}`), overriding `write()` in `DspCore` and `psFrameBuffer`; patching `Adafruit_GFX`'s `glcdfont.c` in the Arduino libraries is no longer required.
- Added selectable display text codepages via `DSP_CODEPAGE` in `options.h` / `myoptions.h`:
  - `DSP_CODEPAGE_CP1251` (default; Russian/Ukrainian/Belarusian/Bulgarian/Serbian),
  - `DSP_CODEPAGE_CP1252` (Western Europe: English, German, French, Spanish, Italian, Portuguese),
  - `DSP_CODEPAGE_CP1250` (Central Europe: Polish, Czech, Slovak, Hungarian, Romanian, Croatian),
  - `DSP_CODEPAGE_CP1254` (Turkish).
- Font tables are generated in `src/displays/fonts/glcd_cp*.h` by `fonts/make_glcd_codepages.py`; `fonts/glcdfont.c` is updated to a true CP1251 table (private display icons remain in control codes `0x01..0x1F`).
- Extended UTF-8 display transcoding supports the selected codepage, case conversion, and ASCII/transliteration fallback for unsupported characters; LCD 1602/2004 and Nextion keep their own handling.

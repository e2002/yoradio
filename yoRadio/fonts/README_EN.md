# yoRadio fonts and glyph editor

[Русская версия](README.md)

This folder contains the 5×7 font tooling for graphic displays and a visual glyph editor.

## Folder contents

| File | Purpose |
|---|---|
| `glyph-editor.html` | Browser-based visual editor for all 256 glyphs of CP1250/CP1251/CP1252/CP1254. No server or internet connection required. |
| `make_glyph_editor.py` | Rebuilds `glyph-editor.html` with fresh tables from `src/displays/fonts/glcd_cp*.h`. |
| `make_glcd_codepages.py` | Generates `src/displays/fonts/glcd_cp*.h` and `fonts/glcdfont.c`. Applies `fonts/glyph_overrides.json` if present. |
| `glcdfont.c` | Reference/legacy table in Adafruit GLCD format (CP1251). No longer used directly by the firmware. |
| `glcdfont_EN.c` | Source table from which some base symbols are taken (`EN_GLYPH`). |
| `glcdfont_table.html`, `glcdfont_table.png`, `make_font_table.py` | Older helper assets for viewing `fonts/glcdfont.c`. |

## How the firmware uses fonts

- The firmware **no longer needs a patched `glcdfont.c` inside the Adafruit_GFX library**.
- Classic 5×7 text is rendered by the project-owned `src/displays/tools/yofont.{h,cpp}`, via an overridden `write()` in `DspCore` and `psFrameBuffer`.
- The custom `GFXfont` (large clock digits) still works through the standard Adafruit_GFX code path.
- Codepage tables live in `src/displays/fonts/glcd_cp1250.h`, `glcd_cp1251.h`, `glcd_cp1252.h`, `glcd_cp1254.h`.
- Compile-time codepage selection:

```cpp
// options.h / myoptions.h
#define DSP_CODEPAGE DSP_CODEPAGE_CP1251   // default
// #define DSP_CODEPAGE DSP_CODEPAGE_CP1252
// #define DSP_CODEPAGE DSP_CODEPAGE_CP1250
// #define DSP_CODEPAGE DSP_CODEPAGE_CP1254
```

  The same choice is available in [generator](https://e2002.github.io/docs/myoptions-generator.html) (**ADVANCED** → DISPLAY TEXT CODEPAGE).
- Firmware text input is UTF-8; `utf8Rus()` for graphic displays transcodes it into the selected codepage, supports upper-casing, and falls back to ASCII/transliteration for unsupported characters.
- LCD 1602/2004 and Nextion are not affected; they keep their own character handling.
- Interface special symbols (RSSI, degree, IP, play/prev, speaker, pause, list, etc.) live in control codes `0x01..0x1F` and are shared by all codepages.

### Glyph grid

- A glyph is 5 columns × 8 rows, stored as 5 bytes per glyph (bit 0 of each byte = top row).
- Row `6` is the **baseline**.
- Row `7` is **below the baseline**.
- Upper diacritics occupy rows `0..1`; the base letter is compressed from the top so its bottom stays on row `6`.
- Lower diacritics are drawn in row `7` without raising the letter above the top line.

## Using the visual editor

Open `fonts/glyph-editor.html` in a browser (Chrome/Firefox, etc.).

### Features

- Codepage switch: **CP1250 / CP1251 / CP1252 / CP1254**.
- Palette of all 256 glyphs with filter:
  - `0x80–0xFF` — letters and punctuation;
  - all `0x00–0xFF`;
  - changed glyphs only.
- Quick jump by character or hex code: enter `Ü`, `ą` or `0xDC` in `char or 0xNN` and press `Go`.
- 5×8 editor: click/drag pixels; row 6 is highlighted as baseline, row 7 is below baseline.
- Buttons:
  - `Clear` — clear the glyph;
  - `Reset glyph` — restore the original glyph;
  - `Copy C++` / `Paste bytes` — exchange 5 bytes through the clipboard;
  - arrows `↑ ↓ ← →` — shift the whole glyph;
  - `Bytes` field — direct 5-byte editing, e.g. `0x7E 0x11 0x11 0x11 0x7E`.
- Arbitrary text preview at `2×–8×` with a baseline guide; each codepage has its own sample with Polish/Turkish/French/Russian letters.
- `Load .h…` — load an existing `glcd_cpXXXX.h` as the new baseline.
- `Load overrides…` — apply a saved `glyph_overrides.json`.
- `Reset all` — discard all edits.
- `Download .h` — download the updated `glcd_cpXXXX.h`.
- `Download overrides` — download `glyph_overrides.json` containing changed glyphs only.

### Recommended workflow

1. Open `fonts/glyph-editor.html`.
2. Pick a codepage and edit glyphs.
3. Click **Download overrides** and save it as `fonts/glyph_overrides.json`.
4. From the project root run:

```bash
python3 fonts/make_glcd_codepages.py
```

5. Rebuild the firmware. The script updates:
   - `src/displays/fonts/glcd_cp1250.h`
   - `src/displays/fonts/glcd_cp1251.h`
   - `src/displays/fonts/glcd_cp1252.h`
   - `src/displays/fonts/glcd_cp1254.h`
   - `fonts/glcdfont.c` (CP1251, reference)

To replace just one table, click **Download .h** and put the downloaded file over the corresponding `src/displays/fonts/glcd_cpXXXX.h`.

### `glyph_overrides.json` format

Top-level keys are codepage names (`CP1250`, `CP1251`, `CP1252`, `CP1254`); inside are glyphs keyed by byte hex code. Each value is an array of 5 bytes (0–255):

```json
{
  "CP1250": {
    "0xDC": [62, 65, 65, 65, 62]
  }
}
```

To remove an override, delete that glyph from the JSON (or remove the file) and re-run `fonts/make_glcd_codepages.py`.

## Refreshing the editor after table changes

`glyph-editor.html` embeds a copy of the tables from `src/displays/fonts/glcd_cp*.h`. After the tables change (for example after running `make_glcd_codepages.py`), rebuild the editor:

```bash
python3 fonts/make_glyph_editor.py
```

Alternatively, use `Load .h…` inside the editor to load the required `glcd_cpXXXX.h` manually.

## Requirements

- Python 3 (standard library) for `make_glcd_codepages.py` and `make_glyph_editor.py`.
- A modern web browser for the editor.

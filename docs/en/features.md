# Feature details

[简体中文](../zh/features.md) | English | [日本語](../ja/features.md)

## Supported import formats

| Format | Extension | What AutoZWJ reads |
|--------|-----------|--------------------|
| REAPER project | `.rpp` | Track folders, audio and video items, SECTION LOOP, and TEXT/NOTES |
| Standard MIDI | `.mid` | Multiple tracks, CC7 Volume, CC10 Pan, Pitch Bend, and tempo changes |
| UTAU project | `.ust` | UST 1.x and 2.0 notes, note velocity, and tempo changes. Rests are skipped. |
| OpenUTAU project | `.ustx` | Multiple tracks and Voice Parts, note positions, pitches, lyrics, `vel` expressions, and tempo changes |
| LRC lyrics | `.lrc` | `[mm:ss.xx]` and `[mm:ss:xx]` timestamps, including multiple timestamps per line. JSON lines are skipped. |

## Generating objects from templates

1. Select one or more existing objects on the timeline.
2. AutoZWJ reads their aliases and takes the effect chain beginning at `[Object.0]` or `[0.0]`.
3. Each new object uses the template's effect chain with updated playback position, speed, loop settings, and frame range.
4. Hidden keys such as `Group=1` and `Group2=1` are preserved.

### Normalizing alias section headers

`get_object_alias()` returns `[Object]` and `[Object.N]`. `create_object_from_alias()` accepts `[0]` and `[0.N]`. AutoZWJ changes `[Object.N]` to `[0.N]` when it extracts the template chain.

## Multi-Template Mapping

Select at least two templates to choose one of these strategies.

### Sequential

Cycles through the templates by index. With three templates, **Forward** runs `0 → 1 → 2 → 0`, and **Reverse** runs `2 → 1 → 0 → 2`. **Shuffle** derives the order from a hash of the project file path.

### Random

AutoZWJ uses a hash of the project file path and the global object index to pick a template. Repeating generation under the same conditions gives the same assignment. With **No Consecutive Repeat** enabled, picking the previous object's template advances to the next template in the list.

### Chord Map

Set **Multi-Note Strategy** to **All Independent**. Notes starting on the same frame form a chord. AutoZWJ assigns a template based on each note's position in that chord. `chord.index` is the note's position, starting at 1. `chord.count` is the number of notes in the chord.

### Animation Sequence [beta]

The selected templates form an animation in timeline order. Its source range starts at the earliest start frame and ends at the latest end frame. AutoZWJ allocates layers for the sequence as a group and preserves the relative layer positions within it.

With **Allow Stretching** enabled, AutoZWJ fits the whole sequence to the note range calculated by the sync mode, scaling the object durations and gaps proportionally. With it off, AutoZWJ keeps the original durations where possible and trims any part that extends past the note.

This mode is in beta. Some template chains, layer strategies, and complex chord combinations still have limited test coverage.

## Layer allocation

**Optimize** uses greedy first fit. Starting at `base_layer`, it checks each layer and reuses the first one whose last object ends before the new object starts. If none is available, it opens another layer.

### Layer Strategy

- **Optimize** (0) reuses available layers to keep the layout compact.
- **Accumulate** (1) tries to put each new object on a new layer. It reuses layers only when there is a conflict across all layers.
- **Alternate Line** (2) puts odd-indexed and even-indexed objects in separate layer groups and optimizes each group independently.

### Reverse Layer Order

Reverses the order after allocating layers. The highest layer number becomes the lowest, and the layers in between are reversed too.

## Frame calculation

AviUtl2 display frames start at 1. When matching an object's duration to a note, AutoZWJ calculates the start and end positions before rounding them to display frames.

```
obj_fp = pos * fps + 1.0
bf = obj_fp + length * fps - 1
sf = frame_round(obj_fp)       // Display start frame
ef = frame_round(bf)           // Display end frame
```

Layer allocation uses the output frames `sf` and `ef` to check whether a layer is free. **Round Up Frame** (`use_round_up`) is on by default, matching the AviUtl2 BPM grid. Turning it off switches to round-half-up, which can place an object one frame away from the grid.

The `frame` argument to `create_object_from_alias` and `create_object_from_media_file` is zero-based. Pass `sf - 1`. Pass `ef - sf` as `length`, following the host's convention for an inclusive end position.

## Effect chain editor internals

### Parsing an effect chain

`parse_effect_chain()` finds `[0.N]` sections in the template alias. It reads the effect type from `effect.name=` and treats the remaining `key=value` entries as parameters. `find_effect()` looks up the Chinese display name in `effect_dict`.

### Applying parameter bakes

`inject_param_bakes()` looks up the parameter in the target `[0.N]` section. It replaces an existing value or appends a missing parameter. For comma-separated motion parameters, it changes the specified start or end and preserves the method, curve, and other fields. It handles paired parameters with a `.1` suffix independently.

### Inserting presets

`inject_presets()` splits the existing chain into sections and inserts presets such as flips at the requested locations. When there are multiple presets, it uses a stable sort by position. It then renumbers the sections.

### Evaluating expressions

`ExprEvaluator` uses recursive descent. The grammar below defines operator precedence.

```
expr     = or_expr
or_expr  = and_expr ( "||" and_expr )*
and_expr = eq_expr  ( "&&" eq_expr )*
eq_expr  = rel_expr ( ( "==" | "!=" ) rel_expr )*
rel_expr = add_expr ( ( "<=" | ">=" | "<" | ">" ) add_expr )*
add_expr = mul_expr ( ( "+" | "-" ) mul_expr )*
mul_expr = unary    ( ( "*" | "/" | "%" ) unary )*
unary    = ( "!" | "-" ) unary | primary
primary  = number | identifier [ "(" args ")" ] | "(" expr ")"
```

Math functions include `abs`, `floor`, `ceil`, `round`, `sin`, `cos`, `sqrt`, `pow`, `min`, `max`, and `clamp`. `rand(min, max)` and `rand_int(min, max)` are deterministic for a given seed. `map_pitch(lo, hi)` maps `note.pitch_ratio` linearly into the specified range.

## Saving project settings

AutoZWJ uses `PROJECT_FILE` to write import settings and project history to the AviUtl2 project under `rppinexo.` keys.

| Key | Value |
|-----|-------|
| `rppinexo.file_path` | Path of the currently loaded project file |
| `rppinexo.history_N` | Path of history entry N |
| `rppinexo.history_offset_N` | Base time offset for history entry N |
| `rppinexo.alt_flip` / `flip_type` / `flip_counter_mode` | Flip settings |
| `rppinexo.mapping_strategy` / `mapping_sequential_order` / `mapping_no_consecutive` | Template mapping settings |
| ... | Remaining `OutputConfig` fields |

When reading settings, `load_project_state_from_project_file()` clears the current project state before reading from the new project's `PROJECT_FILE`.

## Drag and drop

Drop a `.rpp`, `.mid`, `.midi`, `.ust`, or `.ustx` file onto AviUtl2. AutoZWJ parses it and adds it to the project history. If nothing happens, check that the extension is enabled in AviUtl2's input plug-in settings.

## BPM grid sync

`src/tools/tempo/tempo_apply.cpp` writes the tempo map with `set_grid_bpm_list` and REAPER `MARKER` entries with `set_mark_frame`.

### Converting tempo maps

`tempo_map_to_bpm_info()` in `src/parsers/tempo_convert.h` converts MIDI and RPP tempo maps into `BPM_INFO[]` using seconds. When multiple events share a timestamp, the time signature takes precedence over tempo.

The base time offset is added to each `BPM_INFO.start` and `offset` stays 0. Beat lines for each tempo change start at its own `start` and follow `beat`. RPP markers use the same base time, scene frame rate, and rounding setting. Their names are saved as marker memos.

### Applying the grid

Choose **Tools → Apply BPM Grid to Timeline**. AutoZWJ writes the grid through the `call_edit_section_param` callback. Apply the grid manually when needed.

## Localization (i18n)

### Language resources

| File | Language |
|------|----------|
| `src/i18n/lang/zh-CN.ini` | Simplified Chinese (default) |
| `src/i18n/lang/en.ini` | English |
| `src/i18n/lang/ja.ini` | Japanese |

At build time, CMake embeds the language files in `i18n_embedded.h` using `configure_file()`. AutoZWJ reads the embedded translations at runtime.

### Detecting and switching languages

On first launch, `HostLangDetector` checks AviUtl2's interface language through the SDK's `get_language_text()`. If detection fails, AutoZWJ calls `GetUserDefaultLocaleName()` for the system locale.

Use **Language** to choose **中文** (`zh-CN`), **English** (`en`), or **日本語** (`ja`). The selection is saved in the `[AutoZWJ]` section of `%APPDATA%\AutoZWJ\settings.ini`.

### API

```cpp
void i18n_init();                          // Load embedded resources and read settings
const char* tr(const char* zh_key);        // Look up a key or return the source text
std::string tr_str(const char* zh_key);    // Return the translation as std::string
void set_language(Lang lang);              // Switch languages and save the selection
Lang get_language();                       // Return the current language
template<typename... Args>
std::string tr_fmt(zh_key, args...);       // Format a translation using C++20 std::format
```

Interface strings use `tr()` to look up translations by their Chinese source text. At runtime, the AviUtl2 SDK's `get_language_text()` supplies translated effect names.

## Interface fonts and Simplified Chinese

AviUtl2's default theme font, `Yu Gothic UI`, lacks some Simplified Chinese glyphs, so those characters may appear as question marks. Some fonts cover the characters but use Japanese glyph forms. AutoZWJ checks the font under a Simplified Chinese host and fills in missing glyphs.

1. On first launch, AutoZWJ checks the host language with `get_language_text()`. It corrects the font only when AviUtl2 is in Simplified Chinese and writes `font_auto_setup_done` to `AutoZWJ.preferences.ini`. Later launches preserve the user's font choice.
2. `src/ui/font_support.cpp` enumerates installed fonts so that a GDI substitution won't pass for the requested font. A font must cover the Simplified Chinese test text and declare the GB2312 code page in its signature. Fonts that declare only the Japanese code page, such as `Yu Gothic UI`, `Meiryo`, and `MS Gothic`, are excluded.
3. If the current font fails the check, AutoZWJ tries `Microsoft YaHei`, `Microsoft YaHei UI`, `Noto Sans SC`, `DengXian`, then `SimSun`, and uses the first suitable one. If none works, it keeps the current font and writes an `AutoZWJ:` message to the host console.
4. When the main font lacks Simplified Chinese glyphs, the ImGui font atlas fills them in with Microsoft YaHei.

Open **Tools → Preferences...**. Under **Font**, select **Follow AviUtl2 theme** or choose a font. **Reset to Default** also resets the first-launch marker.

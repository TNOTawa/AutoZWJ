# Build guide

[简体中文](../zh/build.md) | English | [日本語](../ja/build.md)

## Dependencies

| Tool | Version | Notes |
|------|---------|-------|
| MinGW-w64 | g++ 15.2 or later, with C++20 | Builds the statically linked plugin |
| CMake | 3.20 or later | Build system |
| AviUtl2 SDK | `aviutl2_sdk` Git submodule, a mirror tracking upstream `main` | Headers are in `include/aviutl2_sdk/` within the submodule |
| Dear ImGui | Fixed revision of the docking branch | Source is in `src/thirdparty/imgui/`. See [VENDOR.md](../../src/thirdparty/imgui/VENDOR.md) for the revision. |
| DirectX 11 SDK | Included with Windows | |

## Build

After cloning the repository, initialize the SDK submodule from the repository root.

```powershell
git submodule update --init
```

Use a Debug build for local development. It includes full debug symbols and is about 20 MB.

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -G "MinGW Makefiles"
cmake --build build
```

MinGW Makefiles uses one build type per build directory. To switch between Debug and Release in the same directory, rerun the configuration command with the desired `-DCMAKE_BUILD_TYPE`.

The build produces `build/AutoZWJ.aux2`.

## Versioning and releases

Set the version in `project(AutoZWJ VERSION x.y.z)` in `CMakeLists.txt`. CMake uses `src/version.rc.in` to populate the DLL metadata, including the file version and author TNOTawa.

To publish a release, update the version in `project()`, commit and push the change, then create and push the matching `v*` tag. For example, for version 0.2.7, run `git tag v0.2.7` followed by `git push origin v0.2.7`.

The [GitHub Actions workflow](../../.github/workflows/build.yml) checks that the tag matches the CMake version, builds with MSYS2 UCRT64 and Ninja in Release mode, and attaches `AutoZWJ.aux2` to a GitHub release.

## Source layout

```
.github/workflows/build.yml      # Builds and publishes a Release when a tag is pushed
aviutl2_sdk/                     # AviUtl2 SDK submodule, headers in include/aviutl2_sdk/
src/
├── plugin.h/cpp                    # Plugin entry point, callbacks, generation, layer allocation, variable binding
├── i18n/
│   ├── i18n.h/cpp                  # Localization runtime (tr/tr_str/tr_fmt)
│   └── lang/
│       ├── zh-CN.ini               # Simplified Chinese resources, keyed by the source text
│       ├── en.ini                   # English resources
│       └── ja.ini                  # Japanese resources
├── parsers/
│   ├── rpp/rpp_parser.h/cpp        # REAPER .rpp parser
│   ├── midi/midi_parser.h/cpp      # SMF .mid parser
│   ├── ust/ust_parser.h/cpp        # UTAU .ust parser
│   ├── ustx/ustx_parser.h/cpp      # OpenUTAU .ustx parser
│   ├── lrc/lrc_parser.h/cpp        # LRC lyrics parser
│   └── tempo_convert.h             # Shared tempo_map to BPM_INFO[] conversion (header only)
├── codec/codec.h/cpp               # Character encoding conversion (UTF-8, wide strings, CP932)
├── chain/template_chain.h/cpp      # Template effect chain extraction and parsing
├── generation/generation.h/cpp     # Calculates the objects to generate
├── effect/effect_dict.h/cpp        # ExEdit2 effect and parameter names
├── script/
│   ├── expr_evaluator.h            # Recursive descent evaluator (header only)
│   └── variable_subst.h            # $var$ substitution (header only)
├── application/
│   ├── import_service.h/cpp        # Dispatches to the parser for each format
│   └── project_controller.h/cpp    # Project selection and history
├── adapters/
│   └── project_file_store.h/cpp    # Reads and writes project settings and history
├── ui/
│   ├── file_picker.h/cpp           # Win32 file picker
│   ├── imgui_window.h/cpp          # Standalone Dear ImGui and DX11 window
│   ├── ui_config.h                 # Interface fonts, colors, and themes
│   ├── ui_components.h/cpp         # Track tree, import pages, and settings
│   └── effect_chain_editor.h/cpp   # Parameter bakes, variables, and preset placement
├── tools/
│   └── tempo/tempo_apply.h/cpp     # BPM grid sync
├── version.rc.in                   # VERSIONINFO template for the version and author
└── thirdparty/imgui/               # Pinned Dear ImGui docking source
```

## Design notes

### Generating objects from templates

Set up an object on the timeline and select it as a template. New objects use its effect chain with updated playback position, speed, and loop settings. Different types of media can use the same generation process.

### Importing and generating

AutoZWJ first parses the project and previews the tracks. After choosing a template, use **[AutoZWJ] Configure Import...** to choose what to generate.

### Empty tracks

The track tree shows empty tracks in gray. AutoZWJ skips them during generation.

### String encodings

| File or interface | Encoding |
|-------------------|----------|
| `.object` files | UTF-8 |
| Plugin API names | Wide strings (`LPCWSTR`) |
| Plugin API aliases | UTF-8 (`LPCSTR`) |
| `PROJECT_FILE` keys and values | UTF-8 |
| RPP files | CP932 or UTF-8 (detected and converted automatically) |

### Alias round trips

When you create an object with `create_object_from_alias()` and read it back with `get_object_alias()`, AviUtl2 drops nonstandard sections. Store custom data in `PROJECT_FILE`.

### C++20

`tr_fmt` formats translations with `std::format`, and interface colors are calculated with `constexpr`. CMake embeds the language files at build time with `configure_file()`.

## References

- [AviUtl2 / AviUtl ExEdit2 Plugin SDK](https://spring-fragrance.mints.ne.jp/aviutl/)
- [Dear ImGui](https://github.com/ocornut/imgui)

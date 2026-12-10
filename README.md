<p align="center">
  English |
  <a href="docs/zh/README.md">简体中文</a> |
  <a href="docs/ja/README.md">日本語</a>
</p>

<p align="center">
  <img src="docs/images/logo.svg" alt="AutoZWJ" width="180">
</p>

<h1 align="center">AutoZWJ</h1>

<p align="center">
  An AviUtl2 plugin for aligning clips in Otomad and YTPMV projects.
</p>

<p align="center">
  <a href="https://github.com/TNOTawa/AutoZWJ/releases/latest">
    <img src="https://img.shields.io/github/v/release/TNOTawa/AutoZWJ?display_name=tag" alt="Latest release">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ/blob/main/LICENSE">
    <img src="https://img.shields.io/github/license/TNOTawa/AutoZWJ" alt="License">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ/releases/latest">
    <img src="https://img.shields.io/github/downloads/TNOTawa/AutoZWJ/total" alt="Downloads">
  </a>
  <a href="https://github.com/TNOTawa/AutoZWJ">
    <img src="https://img.shields.io/github/stars/TNOTawa/AutoZWJ" alt="Stars">
  </a>
  <img src="https://img.shields.io/github/last-commit/TNOTawa/AutoZWJ" alt="Last commit">
</p>

AutoZWJ reads REAPER projects (`.rpp`), MIDI files (`.mid`), UTAU projects (`.ust`), OpenUTAU projects (`.ustx`), and LRC lyrics (`.lrc`). Select objects on the AviUtl2 timeline as templates, then generate new objects using the timing in the imported file.

## Features

- New objects inherit their template's effects and parameters. AutoZWJ places them below the template and reuses layers where possible.
- With multiple templates, choose **Sequential**, **Random**, **Chord Map**, or **Animation Sequence [beta]**.
- View the template's effects in the effect chain editor. Select which parameters to bake and enter a fixed value, a variable, or an expression such as `$note.velocity$ / 127 * 200`.
- Match objects to note lengths, stretch them to the next note, use a fixed frame count, or fill gaps. You can also hold the last frame and extend that hold to the next note.
- Alternate flips, choose how to handle simultaneous notes, or place odd and even objects on alternating rows.
- Apply a MIDI or REAPER tempo map to the AviUtl2 BPM grid.
- The interface comes in Simplified Chinese, English, and Japanese. AutoZWJ detects AviUtl2's interface language on first use.
- AutoZWJ reads the current scene's frame rate and resolution and saves your import settings.

## Installation

### Install with AviUtl2 Catalog

Use [AviUtl2 Catalog](https://github.com/Neosku/aviutl2-catalog) to install and update AutoZWJ.

### Install by drag and drop

Drop `AutoZWJ.aux2` onto the AviUtl2 preview window. AviUtl2 installs the plugin automatically.

### Install manually

Put `AutoZWJ.aux2` in the AviUtl2 `Plugin` directory, then launch AviUtl2.

## Quick start

1. Select an object on the timeline to use as a template. Right-click it and choose **[AutoZWJ] Configure Import...**. If the timeline is empty, add a clip first or start by dropping in a project file.
2. If no project is loaded, AutoZWJ opens **Import Project**. Drop a `.rpp`, `.mid`, `.ust`, or `.ustx` file onto AviUtl2, choose a recent file from **Select recent REAPER file...**, or click **Browse...**. Check the track preview, then click **Confirm Import**.
3. On the configuration page, select the tracks to generate, adjust the settings, and click **OK** or **Apply**.

[Usage guide and feature details](docs/en/index.md)

## Build

You need MinGW-w64 (g++ 15.2 or later) and CMake 3.20 or later. The AviUtl2 SDK is a Git submodule, and the Dear ImGui source is included in `src/thirdparty/imgui`. After cloning, run these commands from the repository root.

```powershell
git submodule update --init
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -G "MinGW Makefiles"
cmake --build build
```

The build produces `build/AutoZWJ.aux2`. Pushing a `v*` tag triggers a Release build and publishes it to GitHub Releases. [Build guide](docs/en/build.md)

## References

- [AviUtl2 / AviUtl ExEdit2 Plugin SDK](https://spring-fragrance.mints.ne.jp/aviutl/)
- [Dear ImGui](https://github.com/ocornut/imgui)
- [RPPtoEXO ver2.0](https://github.com/Garech-mas/RPPtoEXO-ver2.0)
- [OtomadHelper](https://github.com/otomad/OtomadHelper)
- [om_midi](https://github.com/otomad/om_midi)
- [import_midi_tempos.aux2](https://github.com/sevenc-nanashi/import_midi_tempos.aux2)
- [UltraPaste](https://github.com/zzzzzz9125/UltraPaste)

## Contributing

Bug fixes, features, documentation updates, and translations are welcome.

1. Fork the repository and create a working branch.
2. Run the relevant builds and tests before committing your changes.
3. Open a pull request that explains what changed, why, and how you tested it.

For larger features or architectural changes, open an issue to discuss the approach first.

<p align="center">
  <a href="https://github.com/TNOTawa/AutoZWJ/graphs/contributors">
    <img src="https://contrib.rocks/image?repo=tnotawa/autozwj" alt="Contributors">
  </a>
</p>

## Reporting issues

Search [Issues](https://github.com/TNOTawa/AutoZWJ/issues) to see if someone has already reported the bug or suggested the feature. When opening a bug report, include what you can from this list.

- AutoZWJ, AviUtl2, and Windows versions
- Project format (RPP, MIDI, UST, USTX, or LRC) and steps to reproduce the problem
- What you expected and what happened
- Relevant logs and screenshots, plus a minimal sample with private information removed if needed

## Donate

If AutoZWJ has helped you, you can support its development through either link below.

<p align="center">
  <a href="https://ifdian.net/a/tnotawa">
    <img src="https://img.shields.io/badge/Afdian-Sponsor-946CE6?style=flat-square" alt="Support on Afdian">
  </a>
  <a href="https://tnot.fanbox.cc/">
    <img src="https://img.shields.io/badge/pixivFANBOX-Sponsor-0096FA?style=flat-square" alt="Support on pixivFANBOX">
  </a>
</p>

## License

MIT License

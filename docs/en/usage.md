# Usage guide

[简体中文](../zh/usage.md) | English | [日本語](../ja/usage.md)

## Workflow

Load a project, choose your templates, then adjust the settings and generate objects.

### Load a project

#### From the context menu

Select any object on the timeline, right-click it, and choose **[AutoZWJ] Configure Import...**. If no project is loaded, AutoZWJ opens **Import Project**, where you can choose or drop in a project file.

> If the timeline is empty, add a clip to use as a template or start by dropping in a project file.

#### Drag and drop

Drop a `.rpp`, `.mid`, `.ust`, or `.ustx` file onto the AviUtl2 window. AutoZWJ detects the format and parses the file. If nothing happens, check that the extension is enabled in AviUtl2's input plug-in settings.

#### Recent REAPER files

The **Select recent REAPER file...** dropdown reads the recent files from `REAPER.ini`.

### Configure and generate

1. Select one or more timeline objects as templates. The new objects inherit their effect chains and parameters.
2. Right-click the selection and choose **[AutoZWJ] Configure Import...**. Select the tracks to generate and adjust the settings.
3. Click **OK** to generate the objects and close the window, or **Apply** to generate them and keep the window open.

## Interface

### Navigation bar

| Control | What it does |
|---------|--------------|
| Tools → Apply BPM Grid to Timeline | Applies the current project's tempo map to the AviUtl2 BPM grid and writes any REAPER markers to the timeline. |
| Tools → Feature Switches | Enables or disables AviUtl2 context menu entries. Restart AviUtl2 to apply the changes. |
| Language | Switches between **中文**, **English**, and **日本語**. |
| Effect Chain Editor | Opens or closes the effect chain drawer on the right. |

To load another file, choose **Import New Project...** from the project dropdown at the top of the configuration page. Click **Confirm Import** after loading the file to return to the configuration page.

### Import Project

- **Select recent REAPER file...** reads the `[Recent]` list in `%APPDATA%\REAPER\REAPER.ini`.
- **Browse...** opens the file picker.
- **Base Time (sec)** offsets the entire project. Positive values move it later and negative values move it earlier.
- **Track Selection** shows a read-only preview. Empty tracks are grayed out.

AutoZWJ remembers the offset for each project file and restores it when you open that file again.

### Configuration page

#### Left column

**Track Selection** preserves REAPER's folder hierarchy. Select tracks individually or use **Select All**, **Cancel** to clear the selection, or **Invert**. Empty tracks are grayed out and skipped during generation.

#### Middle column

**Scene Info** shows the current AviUtl2 scene's frame rate, resolution, and sample rate.

| Flip setting | What it does |
|--------------|--------------|
| Alternate Flip | Applies a flip or rotation to alternating objects. |
| Flip Direction | Choose **Horizontal Flip**, **Vertical Flip**, **Rotate CW**, or **Rotate CCW**. |
| Counter Mode | **All** counts all generated objects in order. **Layer** counts the objects on each layer separately. |

**Object-Note Sync**

| Sync Mode | Result |
|-------------|--------|
| Snap to Note | Matches the object duration to the note length. |
| Stretch to Next | Extends the object to the start of the next note. |
| Stretch to Fixed | Sets the duration to the number in **Fixed Frames**. |
| Gap Only | Generates objects only in the gaps between notes. |
| Gap & Stretch Fixed | Generates objects of a fixed frame count in the gaps. |
| Stretch and Hold Last Frame | Uses a fixed frame count for the first segment. Short notes and the held segment can extend to the next note. |

**Layer Strategy**

| Option | Result |
|--------|--------|
| Optimize | Reuses available layers to keep the layout compact. |
| Accumulate | Tries to put each new object on a new layer. |
| Alternate Line | Places odd and even objects in separate layer groups. |

**Multi-Note Strategy**

| Option | Result |
|--------|--------|
| All Independent | Generates a separate object for each note. |
| Nth Track Only | Keeps objects assigned to the Nth layer. |
| Last Nth Track Only | Keeps objects assigned to the Nth layer from the end. |

**Multi-Template Mapping** is available when at least two template objects are selected.

| Strategy | Result |
|----------|--------|
| Sequential | Cycles through the templates using **Forward**, **Reverse**, or **Shuffle**. |
| Random | Picks a template for each object. Repeating the import with the same project and settings gives the same result. Use **No Consecutive Repeat** to avoid picking the same template twice in a row. |
| Chord Map | Assigns a template based on a note's position in its chord. |
| Animation Sequence [beta] | Treats the selected templates as an animation sequence for one note. **Allow Stretching** controls whether the sequence stretches or keeps its original timing and is trimmed to fit. |

#### Bottom buttons

| Button | What it does |
|--------|--------------|
| Select File... | Closes the window and opens the project file picker. |
| Apply | Generates objects and keeps the window open. |
| OK | Generates objects and closes the window. |

In **Stretch and Hold Last Frame**, **Stretch to Next Note** is on by default. It extends short notes and held segments to the next note with a different start frame. Turn it off to stop at the end of each note. The held segment is named `Item x.1` and shares its note number with the first segment, `Item x`.

In **Animation Sequence [beta]**, **Allow Stretching** is on by default. Turn it off to keep the original template durations where possible and trim any part of the sequence that extends past the note.

When **Counter Mode** is set to **All**, alternating flips count from the first object actually generated. Notes removed by **Nth Track Only** or **Last Nth Track Only** are skipped. `Item x` and `$note.index$` still use the full note sequence for numbering.

## Effect Chain Editor

Click **Effect Chain Editor** on the right of the navigation bar to open the three-column drawer.

### Switch templates

With multiple templates selected, use the tabs at the top to switch between them. Each template has its own bake settings and preset positions.

### Effect chain panel

The full effect chain is shown in read-only form. Expand an effect to see its parameters. A count next to the effect name shows how many parameters are selected for baking, such as `Flip (2)` for two. AviUtl2 supplies the effect name in the current language.

### Bake parameters

Select the checkbox next to a parameter and enter one of these values.

| Input | Example |
|-------|---------|
| Fixed value | Enter the number directly. |
| Variable | Enter a name between dollar signs, such as `$note.velocity$`. |
| Expression | Enter an arithmetic or logical expression, such as `$note.velocity$ / 127 * 200`. |

### Motion parameters

For a comma-separated value such as `位置=X,Y,方法,保留|曲线`, the editor handles the start and end separately. The remaining fields stay as they are. Paired parameters such as `位置` and `位置.1` are also supported. These are raw Alias keys.

### Presets

Presets such as flips appear as cards in the effect chain. Drag a card between effects to place it there. The blue line shows where it will land.

### Variable picker

Click the arrow next to the input to choose a variable or function.

- **note.\*** — `pitch`, `velocity`, `index`, `index0`, `duration`, `duration_sec`, `start_frame`, `end_frame`, `pitch_min`, `pitch_max`, `pitch_ratio`, `bpm`
- **item.\*** — `position`, `length`, `playrate`, `loop`, `soffs`
- **midi.\*** — `volume`, `pan`, `pitch_bend`
- **track.\*** — `number`
- **global.\*** — `fps`, `width`, `height`, `item_count`
- **chord.\*** — `index`, `count`
- **Text** — `note.lyric` for LRC lyrics
- **Function** — `rand`, `rand_int`, `map_pitch`, `abs`, `clamp`, `round`, and others

## Project history and window

- The project dropdown lists the last 10 files under **History**. Right-click an entry and select **Delete** to remove it.
- When you switch AviUtl2 projects, AutoZWJ restores the settings for the project you open.
- You can resize the AutoZWJ window independently.

## BPM grid sync

Load a MIDI or REAPER project with tempo information, then choose **Tools → Apply BPM Grid to Timeline**. AutoZWJ reads Set Tempo events from MIDI and `TEMPOENVEX` from RPP.

AutoZWJ converts the tempo map to seconds and adds the base time offset. Each tempo change starts a new set of beat lines at its own position, using its time signature. REAPER `MARKER` entries are written to the timeline in the same operation, with each name saved in the marker memo.

> Apply the BPM grid again after reopening a project. AutoZWJ applies it on demand.

## Language

In **Language**, choose **中文** (Simplified Chinese), **English**, or **日本語** (Japanese). On first launch, AutoZWJ uses AviUtl2's interface language if it can detect it, or the system locale otherwise. Your choice is saved in `%APPDATA%\AutoZWJ\settings.ini`. Effect names also follow the current interface language.

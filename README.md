# Modenfeld '82

**Quantec Room Simulator (1982) inspired audio reverb plugin**  
Formats: **Linux** (`VST3 · LV2 · Standalone`) · **Windows** (`VST3 · Standalone`) · **macOS** (`VST3 · AU · Standalone`) — JUCE / C++17 / CMake

![Modenfeld '82 UI](docs/screenshot.png)

Modenfeld '82 is a pure, time-invariant (zero pitch-modulation) room simulator built around a 16-channel orthogonal modal Feedback Delay Network, independent early reflections and reverb level architecture, switchable 1982 vintage converter modeling, lossless Freeze, and **4-plane orchestral stage depth inputs** (`8 in / 2 out`) into a single shared acoustic space.

---

## Key Features

### Authentic 1982 Quantec-Inspired Modal DSP
- **Time-Invariant 16-Channel Modal FDN (`QrsModalFdn`)**: Normalized 16×16 Walsh-Hadamard mixing with full-cycle ergodic permutation and Thue-Morse L/R symmetry — zero chorus, zero pitch wobble, and dead-center stereo balance.
- **Anti-Metallic Dispersion**: 16 lossless integer in-loop Schroeder allpass diffusers, 4-stage integer stereo input diffusion, 32-tap decorrelated stereo readout, and physically coherent modal-density coupling across all Room Size (`1 m³` – `100,000 m³`) and Decay (`0.10 s` – `100.0 s`) combinations.
- **3-Band RT60 Decay Contour**: Exact per-line monotonic 1st-order Jot/Schlecht low and high shelving filters (`Low Mult`, `Low Freq`, `High Mult`, `High Freq`).
- **Independent Early Reflections & Reverb Levels**: Dedicated `1st Delay` (`0–150 ms`), `ER Lvl` (`-∞ .. 0 dB`), `Pre-Delay` (`0–250 ms`), and `Rvb Lvl` (`-∞ .. 0 dB`) — enabling everything from pure early-reflection rooms to lush diffuse tails.
- **Lossless FREEZE**: Unity-energy crossfaded hold that sustains the active modal field indefinitely without tonal decay or buildup.
- **Vintage '82 / Modern Mode**:
  - **Vintage '82**: Analog input headroom soft-clipping, 4th-order Butterworth anti-aliasing/reconstruction filters (`11.8 / 12.4 kHz`), `32.768 kHz` converter texture, and gain-ranged (companded) 12-bit quantization with TPDF dither.
  - **Modern**: Pristine full-bandwidth floating-point signal path with true-stereo input localization.

### 4-Plane Orchestral Stage Depth (`8 in / 2 out`)
Route up to four stereo depth planes into **one shared room**, controlled continuously via the **`DEPTH`** knob (`0%` flat → `100%` full orchestral staging). Unused aux buses automatically enter zero-CPU sleep, so standard 2-channel stereo tracks work out of the box with no overhead.

| Input Bus | Channels | Typical Role | Acoustic Profile (at `DEPTH = 100%`) |
| :--- | :---: | :--- | :--- |
| **Front In** | `1/2` | Soloists, Vocals, Lead Strings | `100%` ITDG, open sidewalls (`7.2 kHz`), full presence, `0 dB` tail |
| **Mid-1 In** | `3/4` | Woodwinds, Harp, Inner Strings | `64%` ITDG, `6.2 kHz` 2-stage air LPF, `-1.9 dB` ER, `+2.4 dB` tail |
| **Mid-2 In** | `5/6` | Brass (Horns, Trumpets, Trombones) | `34%` ITDG, `3.8 kHz` 2-stage air LPF, `-5.0 dB` ER, `+4.8 dB` tail |
| **Far In** | `7/8` | Percussion, Choir, Organ, Back Wall | `10%` ITDG, `2.5 kHz` 2-stage air LPF, `-8.9 dB` ER, `+7.0 dB` tail |

### 1982 German 2U Rack UI & External XML Presets
- **Proportionally Scalable Vector UI**: `980 × 436` base canvas, freely resizable (`80% – 180%`) with locked 2U aspect ratio.
- **Hardware Telemetry**: Red 7-segment LED displays (`PRE-DLY`, `ROOM SIZE`, `DECAY` / `HOLd`), live `RT60` frequency contour & early reflection impulse plot, 4-plane bus activity LEDs (`1/2 F · 3/4 M1 · 5/6 M2 · 7/8 B`), and dual 12-segment `IN`/`OUT` peak meters.
- **Mix Lock (`LOCK`)**: Keeps `DRY / WET` fixed when auditioning presets on a reverb bus.
- **External XML Preset Manager**: Auto-seeds 17 categorized factory presets on first launch and scans subfolders recursively into submenus:
  - Linux: `~/.config/Haba the Jut/Modenfeld '82/Presets/`
  - macOS: `~/Library/Application Support/Haba the Jut/Modenfeld '82/Presets/`
  - Windows: `%APPDATA%\Haba the Jut\Modenfeld '82\Presets\`

---

## Using 4-Plane Stage Depth in REAPER

1. Create a reverb bus track, insert **Modenfeld '82**, set `DRY / WET = 100%`, and engage **`LOCK`**.
2. Open the track's **Route** dialog and set **Track Channels: `8`** (keep normal stereo Master Send `1/2`).
3. Send instrument tracks to the reverb bus on their respective depth channel pair:
   - Front / Soloists → `Audio: 1/2 ⇒ 1/2`
   - Woodwinds / Keys → `Audio: 1/2 ⇒ 3/4`
   - Brass → `Audio: 1/2 ⇒ 5/6`
   - Percussion / Choir → `Audio: 1/2 ⇒ 7/8`
4. Adjust **`DEPTH`** to taste and watch the live `1/2 F · 3/4 M1 · 5/6 M2 · 7/8 B` bus LEDs confirm active routing.

*(You can also run Modenfeld '82 on an 8-channel group/orchestra bus with `DRY / WET < 100%` — deeper planes automatically receive distance attenuation, air absorption, and subtle acoustic transit delay on the dry path as well.)*

---

## Building with CMake (Linux, Windows, macOS)

Requires **CMake ≥ 3.22** and a **C++17** compiler. JUCE `9.0.7` is fetched automatically via `FetchContent` if no local checkout is passed via `-DJUCE_DIR=/path/to/JUCE`.

| Platform | Built Formats |
| :--- | :--- |
| **Linux** (`x86_64`) | `VST3`, `LV2`, `Standalone` |
| **Windows** (`x86_64`) | `VST3`, `Standalone` |
| **macOS** (`Universal arm64 + x86_64`) | `VST3`, `AU`, `Standalone` |

### Linux
Install system headers (`pkg-config`, `libasound2-dev`, `libjack-jackd2-dev`, `libfreetype-dev`, `libfontconfig1-dev`, `libx11-dev`, `libxcomposite-dev`, `libxcursor-dev`, `libxext-dev`, `libxinerama-dev`, `libxrandr-dev`, `libxrender-dev`, `libxi-dev`, `libgl1-mesa-dev`), then:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

### Windows (Visual Studio 2022)
```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

### macOS (Universal Binary, Xcode)
```bash
cmake -S . -B build -G Xcode
cmake --build build --config Release --parallel
```

Built plugins are placed in `build/Modenfeld82_artefacts/Release/`. Pass `-DMODENFELD_COPY_PLUGIN_AFTER_BUILD=ON` to install them directly to your user plugin directories after building.

*(Note for Unix shells: avoid single quotes `'` in the build directory path, as JUCE's `vst3_helper` post-build shell redirection does not escape them.)*

---

## Project Structure

- [`Source/QrsDsp.h`](Source/QrsDsp.h) — 16-channel modal FDN, early reflections, vintage '82 converter stage, and 4-plane depth engine
- [`Source/QrsParameters.h`](Source/QrsParameters.h) — APVTS parameter layout, logarithmic ranges, and external XML `PresetManager`
- [`Source/QrsLookAndFeel.h`](Source/QrsLookAndFeel.h) — Custom 1982 studio rack LookAndFeel, 7-segment LEDs, peak meters, RT60 display, and bus LEDs
- [`Source/PluginProcessor.h`](Source/PluginProcessor.h) / [`Source/PluginProcessor.cpp`](Source/PluginProcessor.cpp) — JUCE AudioProcessor (`8 in / 2 out` bus layout, state persistence)
- [`Source/PluginEditor.h`](Source/PluginEditor.h) / [`Source/PluginEditor.cpp`](Source/PluginEditor.cpp) — Proportionally scalable 2U rack editor

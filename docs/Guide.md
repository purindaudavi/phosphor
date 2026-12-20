# Phosphor

A portable x64 Windows oscilloscope and music visualizer. Open **Phosphor.exe** in the extracted release, or **bin/Phosphor.exe** after building from source. Start a song in any app playing to the Windows default output. The first view is **Auto**. System playback capture works with the Windows audio device you already use. It requires no microphone or account.

## Make it your own

- **Auto** listens to your music. Give it about two seconds of sound to learn the opening texture. Click the design name to pick a look, press **L** to keep it reacting without changing designs, or **N** to move on. Designs can recur across songs. Auto analyzes the samples locally and never looks up track names.
- **Phosphor → Change color with design** turns on adaptive tinting in Auto. Load **Auto - Prism.json** for the look in the demo. Pick a swatch for a fixed phosphor.
- Try **Christmas - Frost.json**, **Christmas - Crystal field.json** or **Six tides.json** for classic cyan traces. Drag a preset into the window or press **Ctrl+O**. Save changes with **Ctrl+S**. Locked designs and sampled SVG paths travel inside the JSON file.
- **X–Y** draws left versus right directly. Use **XY - DC stereo.json** for unity gain, flat geometry and zero phase adjustment. Most pop mixes produce an abstract trace. Mono usually draws a diagonal. Try **XY - Mono orbit.json** for a quadrature view. Choose Auto for recognizable designs from ordinary songs.
- **Curves** has a snowflake, harmonic orbit, Lissajous, spirograph, Hilbert, Gosper and tiled snowflakes. **Sweep** has a waveform view, AM/FM, spectral ridges and paired tidal lines. Select six traces in Tidal lines for three pairs.
- **SVG** accepts UTF-8 files with real `<path d="…">` elements. Drag in either example. Curves and arcs are flattened, centered and resampled by distance. Different contours have blanked travel. Open strokes retrace in reverse. Convert text, rectangles, circles, clones and other objects to paths first. Styling, fills, clipping and masks are not rendered. Files are limited to 2 MB, 128 contours and 180,000 flattened points. Omit DTD declarations.

### Controls

| Control | Action |
|---|---|
| 1 / 2 / 3 / 4 / 5 | Auto / X–Y / Curves / Sweep / SVG |
| N / L | Next design / lock or unlock Auto |
| Space | Freeze or resume the trace. Input analysis continues |
| Mouse wheel over trace | Zoom |
| Wheel over panel, Page Up / Down, Home / End | Scroll the control panel |
| Drag a slider, Ctrl+wheel, right-click | Adjust, fine-tune, reset |
| G / C | Toggle grid / cycle fixed color |
| Tab | Collapse or show controls |
| B | Borderless, movable, always-on-top window |
| F11 or double-click the scope | Borderless fullscreen |
| Ctrl+O / Ctrl+S / Ctrl+I | Load preset / save preset / import SVG |
| F8 | Save a PNG of the scope without controls |
| Esc | Stop external output first, then close help or leave clean view |
| F1 | Show shortcuts |

For OBS, press **B**, resize the borderless window and add a Window Capture source for Phosphor. Move the pointer outside the window and wait about 1.5 seconds for the hint to fade. Turn off grid or glass in Phosphor if desired. Keep the window unminimized. Record system audio in OBS. The app provides PNG snapshots and clean capture modes. Video recording is handled by OBS. A stop control remains visible whenever external signal output is armed.

### Audio source and troubleshooting

**System audio · Default** follows the default playback endpoint. Open the audio source menu to select a specific output for loopback, an input for a line-in/interface, or the internal test generator. The generator draws without playing through speakers. The refresh icon reconnects audio. No capture is uploaded or recorded to disk by the visualizer.

- If the L/R meters stay still, check which endpoint your player uses. Bluetooth and HDMI can change the default. Some protected or exclusive playback streams cannot be captured by shared loopback. Try an explicit output, then try the internal test. An offline message includes a Windows error code.
- Use **Audio I/O** for mono mix, attack/release, sample smoothing, DC blocking and optional WASAPI exclusive capture on a selected input. If exclusive access fails, switch it off. Inputs require the relevant Windows recording permission. Mono sources duplicate channel 1. Multichannel devices use channels 1 and 2.
- To reduce clutter, shorten persistence and lower bloom. To remove long flyback lines, raise **Blank jumps above** from zero and tune the threshold. Smaller positive values reject more segments. The threshold measures distance between consecutive points, in normalized screen units. Zero turns rejection off.
- Choose a shorter persistence and disable curvature for precise X–Y playback. Gain multiplies input samples. Trims can invert either axis. Offset is applied after scale and rotation. A positive **Y delay** retards the right channel. Phase uses a 127-tap approximate Hilbert transform, so near DC and the top of the band it is less accurate. Leave phase and delay at zero for an unaltered stereo pair.

## External X–Y output

Output is **off at startup**. Presets cannot arm it or change device routing. For a real scope, use a separate stereo line output. Check the interface and oscilloscope manuals for voltage limits, grounding and compatible connections. Disconnect speakers and headphones from that output before enabling it. Start at minimum hardware level. The app is a visualizer, not a calibrated voltmeter. Software gain cannot protect an analog input from overvoltage.

1. Choose **Audio I/O**, scroll to **External scope output**, and explicitly select the destination.
2. Choose the circle test or the first loop from **Curves** or **SVG**. Select the visual mode first. Output channels 1 and 2 carry X and Y. The pair has no physical Z channel. There is no live microphone pass-through.
3. Adjust level and repetition rate, then choose **Enable output** and confirm the named device. Output starts at 0.020 full scale by default and is capped at 0.20. These are digital ratios, not volts. The output worker smooths changes and ramps toward silence if the display stops providing fresh paths. Press **Esc** to stop.
4. Optional WASAPI exclusive output requests sole use of that endpoint. It can fail while another application uses the device. Exclusive output stops when the app loses focus. Use a different endpoint for music and scope output. Shared-mode playback on a captured endpoint will enter its loopback mix.

The low-latency backend is WASAPI exclusive for physical endpoints. ASIO is not implemented.

## Build from source

Target Windows 10 22H2 or Windows 11 x64 with Direct3D 11 feature level 11, Direct2D SVG support and a current graphics driver. A WARP software fallback is available. No separate .NET installation is needed.

1. Install Visual Studio 2022 or Build Tools 2022 with **Desktop development with C++**, the x64 MSVC v143 tools and Windows 11 SDK 10.0.22621 or later. The SDK supplies `fxc.exe` and `rc.exe`.
2. From the extracted project folder run the following in PowerShell. A regular prompt is fine. The script locates Visual Studio with `vswhere` and selects x64. If using a developer prompt, choose the x64 one.

   ```powershell
   .\build.cmd
   .\verify.cmd
   .\bin\Phosphor.exe
   ```
3. HLSL compiles into C++ byte arrays in `build\`. The release build links the C++ runtime statically and uses Windows system libraries. Only `bin\Phosphor.exe` is needed to run. The included icon is ready to use. Its optional source is `tools\make-icon.ps1`.

**Verification** writes logs and PNGs to a fresh folder under `build\`. It exercises DSP, generated geometry, example presets, SVG and JSON, GPU rendering, the WARP fallback and a hidden Win32 window. The hardware test opens default loopback briefly. If it is idle, the test supplies digitally silent shared buffers. It saves only counters and sample format, never captured audio samples. The output synthesizer is checked in memory. No physical input or scope is required. A missing audio endpoint is reported as a skip. Frame throughput in this test excludes display presentation.

**Project map**

| Files | Responsibility |
|---|---|
| `src/audio.*` | WASAPI endpoints, sample conversion, ring buffer and optional output |
| `src/dsp.*`, `src/director.cpp` | Filters, FFT, envelopes, spectral flux, onset detection and composition changes |
| `src/geometry.*`, `src/scenes.cpp`, `src/figures.cpp` | X–Y, sweeps, generators and automatic designs |
| `src/svg.cpp`, `src/presets.cpp` | Direct2D SVG import and validated Windows JSON presets |
| `src/renderer.*`, `shaders/crt.hlsl` | GPU beam, phosphor memory, optics and PNG readback |
| `src/app.*`, `src/commands.cpp`, `src/main.cpp` | Windows message loop, dialogs, keyboard and routing |
| `src/ui.*`, `src/panel.cpp` | Direct2D and DirectWrite controls |
| `src/checks.cpp` | Repeatable checks and the synthesized demo track |

## Engineering notes

**Latency.** [Windows loopback](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording) uses shared mode. Device period, driver buffering and display refresh all affect response. One test PC reported a 10 ms device period. Total end-to-end latency depends on your setup. Raw X–Y consumes new samples without waiting for the FFT. At 48 kHz the 2,048-sample analysis window covers 42.7 ms and advances every 512 samples, or 10.7 ms. Attack and release add adjustable smoothing. Quadrature introduces a 63-sample common delay when enabled. [Exclusive WASAPI](https://learn.microsoft.com/en-us/windows/win32/coreaudio/exclusive-mode-streams) depends on format support and the device's minimum period.

**Coupling.** The default path preserves the supplied DC component. A 5 Hz high-pass can remove a biased center and can also distort slow motion. No automatic recentering or peak normalization occurs in X–Y. The FFT window is centered separately. Hardware AC coupling can remove the original DC before samples reach Windows, or after they leave a DAC. Software cannot restore that lost reference. Use verified DC-coupled inputs and outputs if a stationary offset matters. See [NI's explanation of coupling and sampling](https://www.ni.com/en/support/documentation/supplemental/17/specifications-explained--ni-oscilloscopes-and-digitizers.html).

**Aliasing.** At a 48 kHz sample rate the Nyquist limit is 24 kHz. A repeated 40 Hz loop has 1,200 samples per lap. Abrupt corners and jumps have high harmonics and can fold into visible ripples. Use fewer corners, slower repetition or a higher interface rate. Output averages four substeps per sample and uses a smoothing filter. This reduces sharpness and cannot guarantee alias-free output. Screen blanking does not bandwidth-limit voltage signals.

**Rendering.** A fixed-capacity ring separates the event-driven audio thread from drawing. The GPU rasterizes continuous segments, interpolates subframes, weights dwell and corners, then adds energy to alternating floating-point phosphor targets. Exponential decay with a low-energy tail is followed by two blur scales, tint, scanlines, grille, curvature, glass and vignette. Presentation synchronizes to the display. A 120–144 Hz screen and sufficient GPU capacity are needed to see that many distinct frames per second. The FPS counter measures the running window.

**Automatic designs.** The analyzer tracks sub, low-mid, high-mid and treble energy, positive spectral flux, onsets, stereo spread, pitch-class activity and spectral brightness. When the mono sum nearly cancels, analysis uses the difference channel. A slower profile chooses among 13 designs and sets symmetry. Strong sustained changes or a sequence of detected onsets can trigger a crossfade. Similar musical passages can produce similar artwork. Silence lets raw X–Y fade and leaves gentle motion in the procedural view.

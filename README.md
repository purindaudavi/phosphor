# Phosphor

**A Windows music visualizer and stereo X–Y oscilloscope.** Play a song and watch a glowing trace fold into flowers, waves, snowflakes and other shapes. Switch to X–Y to see the left and right audio channels directly.

[Download for Windows x64](https://github.com/purindaudavi/phosphor/releases/download/v1.0.0/Phosphor-v1.0.0-Windows-x64.zip) · [Releases](https://github.com/purindaudavi/phosphor/releases) · [User guide](docs/Guide.md) · [MIT license](LICENSE)

<p align="center">
  <img src="docs/Auto.gif" alt="Phosphor responding to music with cyan petals, green waves, a gold ringed planet and a pink butterfly" width="510">
</p>

*Auto mode with the Prism preset, shown at 2.4× speed. The demo uses an original synthesized track.*

## Run on Windows

1. Download the **Windows x64** ZIP above. Extract it and run **Phosphor.exe**. The portable build is unsigned.
2. Play music through your default Windows audio device. Keep **Auto** selected and give it a couple of seconds to respond.
3. For the changing colors above, press **Ctrl+O** and choose **Auto - Prism.json**. Press **F11** for fullscreen.

Phosphor processes audio on your PC. Default capture uses WASAPI loopback. You can select another playback device, a recording input or an internal test signal that stays silent on your speakers. External scope output is off by default.

## Explore the modes

| Key | Mode | What it draws |
| --- | --- | --- |
| **1** | Auto | 13 designs selected using frequency balance, stereo width, pitch activity and onsets |
| **2** | X–Y | Left channel on X and right on Y, with DC pass-through, trim, phase and delay controls |
| **3** | Curves | Lissajous and spirograph figures, Hilbert and Gosper curves, or snowflakes |
| **4** | Sweep | Triggered waveforms, AM/FM, stacked ridges and paired waves |
| **5** | SVG | Your own SVG paths resampled by distance and deformed by the music |

Press **N** for another design or **L** to keep the current design responding to the music. Use **B** for a borderless OBS window, **F8** for a clean PNG and **F1** for shortcuts.

![Phosphor running in Auto mode with the stereo meters and control panel visible](docs/Preview.png)

## Build and test

Use Windows x64, Visual Studio 2022 or Build Tools with **Desktop development with C++** and a Windows 11 SDK (10.0.22621 or later). From PowerShell in the checkout, run

```powershell
.\build.cmd
.\verify.cmd
.\bin\Phosphor.exe
```

The application uses C++20, Win32, WASAPI, Direct3D 11, HLSL, Direct2D and DirectWrite. Shaders are embedded in the executable. The checks exercise signal processing, SVG import, presets, rendering, a hidden window and the default playback endpoint.

See the [full guide](docs/Guide.md) for supported SVG commands, device selection, X–Y calibration, hardware output precautions, OBS capture and engineering notes. The [presets](presets/) and [SVG examples](examples/) are ready to drag into the app.

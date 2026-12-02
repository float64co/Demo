# Float64 – 64k demo

A four-scene raymarched demo with a procedural UK garage / dubstep soundtrack, in one C file set.
Win32 + OpenGL 3.3 + winmm, no external libraries. `demo.exe` is under 64 KB (65,536 bytes).

![Float64 – scene i, horizon](screenshot.png)

## Build

Needs MSVC (Visual Studio or Build Tools). From a normal prompt:

```
build.bat          :: -> demo.exe, size-optimised release
build.bat dev      :: -> demo_dev.exe, release plus debugging tools
```

`build.bat` finds `vcvars64.bat` itself if `cl` isn't on `PATH`, and prints the resulting size.

The release links against the Windows 10+ universal CRT (part of the OS) and statically links the
small VC runtime, so it needs **Windows 10 or later** and no redistributable. It also uses
`/FIXED` (no ASLR) to save a few hundred bytes.

## Run

| Command                 | Effect                                          |
|-------------------------|-------------------------------------------------|
| `demo.exe`              | windowed, 1280x720                              |
| `demo.exe -f`           | borderless fullscreen                           |
| `demo.exe -q`           | render scenes at 70% resolution (slower GPUs)   |
| `Esc` / `Q`             | quit                                            |

The demo runs about 110 seconds, then exits. Visuals are clocked from the audio playback position.

## Dev build (`demo_dev.exe`)

| Command                          | Effect                                                    |
|----------------------------------|-----------------------------------------------------------|
| `--wav song.wav`                 | write the soundtrack to a WAV file and exit               |
| `--shot <seconds> out.bmp`       | render the frame at that time to a BMP, plus `out.bmp.txt` with ms/frame |
| `--test`                         | render 12 frames silently and exit (0 = OK)               |

Shader compile errors are written to `shader_log.txt` in dev mode (a message box in release).

## Contents

| Time        | Scene       | Description                                                                    |
|-------------|-------------|--------------------------------------------------------------------------------|
| 0:00–0:27   | i. horizon  | Dark sea at dawn, a huge halo ring rising out of the water and reflecting in the waves. "Float64" title. |
| 0:27–0:55   | ii. nave    | Colonnade with a polished floor, volumetric light shafts through roof gaps, slow tilt up to the sun. |
| 0:55–1:22   | iii. bloom  | The drop. Glassy blob pulsing with the bass, lit and reflecting orbiting neon tubes. |
| 1:22–1:50   | iv. core    | Seven rotating gold rings around a glowing core; dive in, white-out, fade to black, "Float64" end card. |

Scene cuts land on the beat with a flash and a short glitch. Post: HDR float framebuffers, bright-pass
+ horizontal **anamorphic streak**, bloom, chromatic aberration, ACES tonemap, grain, 2.39:1 letterbox.

**Music** (140 BPM, F minor, 64 bars, synthesised at startup): pads and soft 2-step intro, then UK garage
(2-step kicks, shuffled hats, organ stabs, vocal-style chops, plucks, sub), one beat of silence, a half-time
drop with a **pure-sine ~20 Hz sub bass** (nothing above ~90 Hz; the wobble LFO moves its level and pitch),
then both styles combined and an outro. Kick sidechains the music bus; a Schroeder reverb is on the send bus.
Kick, snare and wobble envelopes are fed to the shaders so the picture follows the music.

## Source layout

| File         | Contents                                                                 |
|--------------|--------------------------------------------------------------------------|
| `main.c`     | Window, GL loading, framebuffers, GDI text atlas, audio playback, frame loop |
| `shaders.h`  | GLSL: shared helpers, the four scene shaders, bright/streak/composite passes |
| `song.h`     | Pattern tables (shared with visuals) and all synthesis                   |
| `build.bat`  | MSVC build script                                                        |
| `old/`       | Earlier versions of `main.c`                                             |
| `screenshot.png` | Still from scene i at 0:07.5, used in this README                      |
| `shots/`     | Test renders and exported WAVs from development                          |

Notes for editing shaders: they are stringified with `GLSL(...)`, so no `#` directives or `//` comments
inside the shader text. Each scene shader is concatenated with the shared `glsl_common`.

## Performance

Measured at 1280x720 on an RTX 3000 Ada laptop GPU: scenes 1–3 run at roughly 80–800 fps; scene 4 is the
heaviest at about 55 fps with the camera inside the rings. Use `-q` if fullscreen is choppy.

## Credits

Code, shaders and music by Float64.

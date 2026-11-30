# Bass Saucener

A JUCE-based stereo 808 saturation and tone-shaping VST3 plugin, using the supplied Bass Saucener artwork.

## Included chain

Factory slot 1 starts with the settings you supplied:

| Stage | Setting |
|---|---:|
| Preamp-style saturation | Drive 75% |
| Distortion wet mix | 65% |
| Distortion threshold | 100% (full-scale ceiling) |
| Post level | 100% |
| Bell EQ | 330 Hz, -5.5 dB, Q 1.0 |
| High-pass | 25 Hz |
| Stereo side delay | 3.7 ms |
| Output | 100% |

The saturation stage is processed at **8x oversampling**. The 330 Hz cut and 25 Hz high-pass are conventional IIR filters. The stereo section works on the Mid/Side signal: the mono Mid remains centred and the Side is decorrelated, with the delay applied to Side rather than simply delaying the whole left channel. This is intended to reduce low-end mono damage compared with a full-channel 3.7 ms offset. Always check your own mix in mono.

## Presets

There are four editable slots. All slots initially start from your one supplied chain because only one of your four 808 chains was included in the brief. Select a slot, tweak its controls, then press **SAVE SLOT**. Slot data is included in the DAW project/plugin state.

Send the other three chains (plugin names, modes, and exact knob values) and they can be recreated as the actual factory presets rather than guessed variations.

## Build with GitHub Actions

1. Create a new GitHub repository and upload this project, preserving the `.github/workflows/build.yml` path.
2. Push to `main` (or `master`), or open **Actions → Build Bass Saucener → Run workflow**.
3. Wait for the Linux, Windows and macOS jobs to finish.
4. Open each successful run and download its `BassSaucener-...` artifact.

The artifacts contain VST3 bundles. macOS builds may need signing/notarization for frictionless distribution outside your own machine. The workflow does not sign binaries.

## Build locally

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The project fetches JUCE 8.0.12 with CMake FetchContent, so the first configure requires internet access.

## Notes

- This is a stereo effect plugin; mono-only bus layouts are intentionally not exposed.
- The VU needle is drawn in code over the supplied meter-face artwork.
- The supplied WebP images are converted to PNG in `Assets/` for JUCE compatibility.
- JUCE is licensed under the AGPLv3 or a commercial license. Review JUCE's current licensing terms before distributing a closed-source commercial plugin.
- Audio is not brickwall-limited. Keep output below clipping and use a dedicated limiter if you need a guaranteed ceiling.

# iBomTok FX - implementation target

## Confirmed workflow from Yoshi Audio public descriptions
1. Capture vocal playback (up to 3 min); display waveform.
2. Select effect colour; brush any word or partial phrase; overlap effect regions.
3. Preview solo or in song context, adjust per-region parameters.
4. Render each effect as its own **time-aligned** WAV layer; preserve original vocal.
5. Mouse-drag the rendered WAV from plugin UI to FL Studio Playlist or another host timeline.

## Ten target effects
Backverb (reverse reverb), StutterVox (tempo-synced repeats), ThrowVox (echo/reverb), DeepVox (octave down), HighVox (octave up), Chop (rhythmic gate), Dirt (saturation), Phone (bandpass), Doubler (stereo doubling), Tape Stop (speed ramp).

## Drag-out contract
- Render each painted layer to a separate WAV on disk before initiating drag.
- Export with silence padding from capture start so every layer has the same zero point; align capture start to host timeline for placement.
- Drag uses `juce::DragAndDropContainer::performExternalDragDropOfFiles` with source component, after mouse movement threshold.
- Keep WAV alive after drop; do not delete temp file immediately.
- On FL Studio, drop onto a Playlist audio track; placement and alignment must be tested against host transport/capture offset.
- Different copies must share the product name `iBomTok FX`; filenames for rendered clips can use unique suffixes to avoid overwriting.

## Current source status
The processor is an UNTESTED experimental VST3/AU starter with only rough Stutter, Throw, Deep tone (not pitch-shift), Phone, Dirt, Chop. `DragOutExample.h` shows the external file drag call but is not connected to a waveform renderer or GUI. No WAV rendering, reverse reverb, capture, automation painting, octave shifting, AU/AAX validation, or installation package yet. No claim of exact visual or functional equivalence.

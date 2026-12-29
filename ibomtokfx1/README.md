# iBomTok FX v0.5 compact UX prototype
Windows 11 / FL Studio 2026 development source, not a compiled VST3.
Changes: compact 720x420 editor, automatic render after mouse region selection, automatic re-render when effect changes, hidden temporary WAV cache, drag button for external drop. User no longer needs to choose a folder. A hidden file is still required for OS drag-and-drop.
Important: source is not compiled or FL Studio-tested. The effect processing is experimental, Backverb is currently reverse audio rather than a proper reverse reverb; time alignment is relative to capture start and not guaranteed to song timeline. Presets.json is research-only, not wired to UI. Not production-ready.
To compile: install JUCE in a JUCE subfolder, Visual Studio 2022 C++ workload and CMake 3.22+, then run `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` and `cmake --build build --config Release` in a Developer PowerShell.

# Changelog

## 0.8.0

- Added Custom and Capture MIDI page selection in Launchpad X Programmer Mode.
- Added virtual MIDI ports for channel 16 TapeDAW controls and LED feedback. Sampler memory confirmation and cancellation moved to the right edge.

## 0.7.0

- Reworked the native JUCE window as a resizable rack-style panel with tactile controls, segmented meters, and a recording-time display.
- Added recorded-duration readouts and independent activity lamps to the bank buttons.

## 0.6.0

- Added selectable MIDI input and output with saved port selections.
- Added Launchpad X Programmer Mode, generic MIDI controls, and RGB LED feedback.
- Unified GUI and MIDI memory confirmation and fader state.

## 0.5.0

- Added stereo peak meters for device input and sampler playback, and transport progress with the active playback bank.
- Saved explicit JUCE audio setup changes and restored them on startup with default-device fallback.
- Smoothed playback speed and volume and added short fades for transport starts, stops, and retriggers.

## 0.4.0

- Loop modes take the latest bank selection when the current cycle finishes.
- Clearing all banks stops at the next playing bank boundary.
- Added timing tests for bank changes, single-bank loops, all-off stops, and fractional device-rate transitions.

## 0.3.0

- Enabled the JUCE ASIO backend in Windows builds with the bundled headers.
- Documented Voicemeeter Banana ASIO routing and a low-buffer Windows smoke test.

## 0.2.0

- Added live JUCE stereo input and playback-only output with selectable devices and channels.
- Added streaming anti-aliased conversion to 33 kHz and transport, speed, volume, and memory confirmation controls.
- Added a command queue, atomic state publication, and rate-change handling that preserves sample memory.
- Changed bank finalization to publish preallocated recording references without copying audio.
- Added synthetic checks for sample-rate conversion, filter rejection, callback routing, take reuse, and device restart.

## 0.1.0

- Added CMake targets for a standalone JUCE window, a JUCE-independent sampler core, and CTest.
- Added bank and memory controls with a selected-capacity readout.
- Added stereo 12-bit storage, bank partitioning, transport, variable-speed rendering, and synthetic core checks.
- Added Windows build, test, and cleanup scripts and the project documentation.

# Project status

## v0.8.0

The sampler keeps ownership of the Launchpad X and switches between the sampler and TapeDAW pages with Custom and Capture MIDI. The new virtual ports forward channel 16 controls and accept LED feedback. Confirmation and cancellation moved to the top two right-edge buttons.

The Linux Debug desktop built against the pinned JUCE release. Linux Debug and Release core tests passed. Injected MIDI checks covered page selection, exclusion of sampler actions while the TapeDAW page is active, and filtering of LED feedback. Windows loopMIDI and physical Launchpad X verification are pending.

## v0.7.0

The native JUCE rack panel groups the sampler controls, displays recording capacity and stored bank durations, and shows bank activity independently of the current selection. It uses a custom LookAndFeel with native JUCE control semantics. The Launchpad map and sampler command paths are unchanged.

The user confirmed v0.6.0 worked and approved the Launchpad layout. Linux Debug and Release core tests passed for v0.7.0, including the stored-duration telemetry check. Desktop source passed a strict syntax check against the pinned JUCE headers. Windows visual and interaction checks are pending.

## v0.6.0

Generic MIDI and Launchpad X share sampler commands and state. MIDI events enter a bounded queue and are dispatched from a JUCE message-thread timer to the existing audio command queue. MIDI input timing includes message-thread scheduling and the next audio callback. LED changes are batched at about 31 Hz; initial connection and reconnection send a full frame. Port settings and the Live Mode restore option are stored locally. A missing or ambiguous MIDI port can be reselected in the window.

The user verified the v0.5.0 Windows live test and reported all tests passed. Linux core tests cover MIDI messages, pads, fader limits, LED state and SysEx formatting. Windows MIDI latency, real port reconnection, and Launchpad LED/Programmer Mode behavior still require physical hardware verification.

The current GUI is the functional performance panel. The dedicated vintage rack-sampler visual design follows controller verification.

## v0.5.0

Stereo peak meters read from the callback and show dBFS in the GUI. Recording progress uses captured frames over the selected capacity. Playback progress uses source frames across the active bank sequence, alongside its currently playing bank. Audio setup is persisted through JUCE XML in the user application-data directory. Failed device restore falls back through the JUCE default-device path.

Speed and playback gain use ramps of up to approximately 8 ms. Transport starts, retriggers, and stops use approximately 2 ms fades at the output. These fades do not move the playback position or apply at ordinary loop and bank boundaries. The callback publishes progress and peak telemetry through lock-free atomics and performs no settings I/O.

The user confirmed v0.4.0 loop switching worked and all tests passed. Linux Debug and Release CTest passed for v0.5.0. The JUCE window source passed a syntax check. Windows visual, audio-driver, and settings-restore checks remain pending. Launchpad X and MIDI support are pending.

## v0.4.0

Rpt and Rpt-Trg adopt the latest bank selection at the end of each cycle, in A–D order, skipping empty banks. All-off stops at the end of the currently playing bank. A bank boundary supplies the beat for this action. The engine carries fractional device-frame time across sequence changes. Trg continues its current one-shot if the selection stays nonempty. Explicit Transport and mode changes retain their existing actions.

The user verified that v0.3.0 worked and its tests passed on Windows. Linux Debug and Release core tests pass for v0.4.0, including the new boundary cases. Windows build and listening checks for this revision are pending.

## v0.3.0

Windows builds enable the JUCE ASIO backend. In Audio settings, a single installed ASIO device supplies the stereo input and output pairs. The sampler uses the same processing and restart path for ASIO and WASAPI. The SDK headers come from the pinned JUCE release.

The user reported that v0.2.0 worked on Windows. In v0.3.0, Linux Debug and Release core builds and CTest passed, and the desktop source passed a syntax check against the pinned JUCE headers. Windows ASIO compilation, driver enumeration, virtual routing, and low-buffer latency are pending verification on Windows. No measured latency is claimed.

Saved audio settings, meters, transport progress, transition smoothing, MIDI, and Launchpad X are still pending.

## v0.2.0

The standalone window opens JUCE audio devices and supports shared-mode Windows Audio with separate input and output selections, stereo pairs, rate, and buffer-size settings. Live transport, trigger modes, speed, playback volume, memory confirmation, bank occupancy, and activity status use the same sampler core as the offline tests.

The input converter uses a polyphase Blackman-windowed sinc filter, with approximately 0.7 ms causal delay at standard 44.1–192 kHz desktop rates. Its history resets on each take and pads the beginning with the first incoming frame. Recording capacity counts emitted 33 kHz frames. At the end of a take the filter is not flushed, so the last fraction of a millisecond of incoming signal can be absent. Input device rates from 8 to 192 kHz are supported. Output carries only the current sampler playback. Missing stereo input blocks new recording. A device stop finalizes an active take, stops playback, and leaves bank contents available after the restart.

JUCE serializes device setup, teardown, and block processing. The device-side session owns mutable sampler state. The message thread sends commands through a fixed-capacity SPSC queue and reads a packed atomic status. Commands from obsolete device streams are ignored. Filter kernels are prepared at device start. Five preallocated take slots consume about 7.6 MiB for PCM. At most four slots are referenced by banks, and the spare slot is the current write target. Publishing an equal split updates bank references without copying PCM, and the logical capacity remains capped at 12 seconds of stereo audio. Playback uses fractional linear interpolation.

The user verified the v0.1.0 Windows build, CTest, and basic window smoke test. For v0.2.0, GCC and CMake built the core in Linux Debug and Release, and CTest passed in both. AddressSanitizer and UndefinedBehaviorSanitizer passed with leak detection disabled. The desktop source passed a C++17 syntax check against the pinned JUCE headers. Full desktop configuration stopped at missing Linux X11 headers, so v0.2.0 still needs a Windows build and live audio smoke test.

Pending work includes fader smoothing and de-clicking, meters and progress, full controller-independent GUI feedback, device-settings persistence, MIDI, and Launchpad X. Controls are enabled after the audio device starts. Reconnect, virtual routing, and real-device latency require Windows testing.

The next milestone is to refine the live interface with levels and transport progress, persist audio settings, and add smoothing and de-clicking before the Launchpad X milestone.

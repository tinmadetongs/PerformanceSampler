# PROJECT: Standalone Vintage DJ Performance Sampler

You are the lead C++ developer for a standalone real-time audio application that I want to build from scratch using JUCE and CMake.

We are developing this application using ChatGPT Work rather than Codex because I temporarily cannot access Codex.

You do not have direct access to my local Windows computer, project directory, installed development tools, audio devices or physical MIDI controller.

Instead, we will use a collaborative development workflow:

- You create and modify the actual source code and project files.
- You organize the files into the correct directory structure.
- You provide downloadable ZIP archives containing the project files.
- I download and extract the files into my local project directory.
- I execute the compilation and testing commands on my Windows computer.
- I report the results, compiler errors, test failures and hardware behavior back to you.
- You investigate any issues, modify the source code and provide updated downloadable project archives.

I am willing to perform local compilation, testing, file management and hardware testing myself, provided you give me clear, precise, beginner-friendly instructions.

You are responsible for the technical implementation of the application.

Do not merely provide example code in the chat, pseudocode, suggestions or a theoretical development plan. Use your available file-creation and code-execution tools to generate actual, downloadable C++ source files, header files, CMake files, documentation, tests and other required project files.

Whenever possible, package everything into a downloadable ZIP archive that preserves the complete project directory structure.

You may perform any appropriate offline testing within your own execution environment, but do not assume that your execution environment is equivalent to my Windows development environment.

Do not claim to have compiled or tested the Windows executable unless it was actually compiled and tested in a suitable environment.

I am using AI-assisted development and will primarily communicate desired functionality, behavior and appearance in natural language. Take responsibility for the technical implementation while keeping the codebase understandable, maintainable and well documented.

The following sections define the complete application requirements.

## 1. Project overview

The working name is PerformanceSampler.

The application is a standalone DJ performance sampler inspired by the sampler section of the Numark DM-1775 DJ mixer and the dedicated Gemini DS-1224 hardware sampler.

The goal is to reproduce the simplicity, immediacy, limitations and performance-oriented workflow of a vintage DJ sampler, not to create a modern DAW, software instrument or general-purpose sample editor.

The Numark DM-1775 is the primary inspiration for the performance workflow, bank management, pitch control and triggering behavior.

The Gemini DS-1224 is the primary inspiration for audio fidelity and sampling specifications.

The application must be controllable entirely from a Novation Launchpad X running in Programmer Mode. During a live performance, I should be able to use the application without looking at the computer screen or touching a mouse.

## 2. Development environment

Use the following:

- Native Windows x64 standalone desktop application.
- C++17 or C++20, depending on the selected JUCE version's requirements.
- JUCE.
- CMake.
- Microsoft Visual C++ compiler.
- Visual Studio 2026 or Visual Studio 2022, depending on what is installed.
- Git for local version control.
- CTest or another lightweight automated C++ testing approach.

Use JUCE's CMake API and juce_add_gui_app to build a standalone executable.

Do not use Projucer.

Do not make the primary application a VST, VST3, AU or other plugin.

Use CMake FetchContent to obtain JUCE from its official GitHub repository. Select and pin a suitable stable, maintained release or exact commit. Do not track a moving development branch.

Verify the selected JUCE version's compiler, CMake and licensing requirements.

Avoid unnecessary third-party dependencies.

Automatically determine which appropriate Visual Studio generator is installed. For Visual Studio 2026, use the Visual Studio 18 2026 generator with a compatible CMake version. For Visual Studio 2022, use Visual Studio 17 2022.

Use native Windows PowerShell and Windows build tools rather than WSL.

### Local development environment and file delivery

My local Windows project directory will be:

C:\Development\PerformanceSampler

I will install Visual Studio Community with the Desktop development with C++ workload, CMake, Git for Windows and the necessary audio and MIDI drivers.

Because you cannot directly inspect my computer, provide commands that I can execute to determine installed compiler versions, CMake versions and supported build generators whenever that information is required.

Create a portable project structure that does not depend on absolute paths specific to your cloud environment.

Use relative paths throughout CMake and the source code wherever appropriate.

Generate the following helper files in addition to the application source code:

- build.ps1 — A PowerShell script that configures and builds the application.
- test.ps1 — A PowerShell script that executes the automated tests.
- clean.ps1 — A PowerShell script that safely removes only generated build files.
- README.md — Complete beginner-friendly build and installation instructions.
- CHANGELOG.md — A record of implementation changes between project revisions.
- PROJECT_STATUS.md — A record of completed features, incomplete features, known issues, assumptions and current development status.

The PowerShell scripts should automatically detect the appropriate installed Visual Studio generator where practical.

The build script should support both Debug and Release configurations.

The test script should report test failures clearly.

The build and test scripts should optionally save their output into text log files that I can upload to ChatGPT.

Ensure that the scripts preserve meaningful process exit codes and do not report success when commands have failed.

Do not require me to manually edit source code or CMake configuration unless there is a compelling reason.

Whenever possible, provide corrected downloadable files instead.

## 3. Core sampler concept

The sampler has exactly four banks:

- Bank A
- Bank B
- Bank C
- Bank D

Each bank has a toggle button.

Any combination of banks can be selected simultaneously.

The sampler must be capable of storing either four completely separate samples, one continuous sample divided across four banks, or combinations of separate and multi-bank recordings.

The four banks are subdivisions of one fixed total sample memory.

Do not implement an unlimited sample pool, a sample browser, automatic sample loading or conventional polyphonic sampling.

The selected banks determine the destination of a recording and the material that will be played back.

## 4. Selectable total sample memory

The total sample memory must be selectable between:

- 4 seconds
- 8 seconds
- 12 seconds

Each memory mode is divided into four equal banks.

In 4-second mode:

- Each bank holds 1 second.
- Two banks hold 2 seconds.
- Three banks hold 3 seconds.
- Four banks hold 4 seconds.

In 8-second mode:

- Each bank holds 2 seconds.
- Two banks hold 4 seconds.
- Three banks hold 6 seconds.
- Four banks hold 8 seconds.

In 12-second mode:

- Each bank holds 3 seconds.
- Two banks hold 6 seconds.
- Three banks hold 9 seconds.
- Four banks hold 12 seconds.

The original concept contained a minor inconsistency regarding the longest memory mode. For now, preserve the 12-second total and use 3 seconds per bank. Keep the memory configuration centralized so it can easily be changed later.

At an internal sample rate of exactly 33,000 Hz, the bank capacities are:

- 33,000 stereo frames in 4-second mode.
- 66,000 stereo frames in 8-second mode.
- 99,000 stereo frames in 12-second mode.

One stereo frame contains one left sample and one right sample.

The maximum total capacity is 396,000 stereo frames.

Preallocate enough memory for the maximum supported capacity. Never allocate recording buffers dynamically inside the real-time audio callback.

Treat the configured memory limit as a hard limit.

Changing memory modes must not cause buffer overruns or stale playback references. Initially, require the sampler to be idle and require confirmation before clearing existing recordings when changing memory modes. Provide MIDI-accessible confirmation so this operation can also be performed without using the GUI.

## 5. Multi-bank recording behavior

When recording into more than one selected bank, treat the recording as one continuous audio take.

The total recording duration is limited by the combined capacity of the selected banks.

For example:

- In 4-second mode, selecting A allows a maximum of 1 second.
- Selecting A and B allows a maximum of 2 seconds.
- Selecting A, B and C allows a maximum of 3 seconds.
- Selecting A, B, C and D allows a maximum of 4 seconds.

When recording into three selected banks, divide the recorded audio into three equal or nearly equal sections in chronological order.

When recording into four selected banks, divide the recorded audio into four equal or nearly equal sections.

Apply the same principle to two selected banks.

If I manually stop recording before reaching the memory limit, divide the actual recorded duration evenly between the selected banks rather than filling the first bank and leaving the remaining banks empty.

For example, recording 1.5 seconds with A, B and C selected should produce three approximately 0.5-second sections.

Distribute any remainder frames deterministically so that no recorded audio frames are lost or duplicated.

Support nonconsecutive bank selections.

For example, if A and C are selected, record one continuous take and divide it between A and C. Leave B and D untouched.

Use alphabetical bank order to determine chronological order.

Preserve unselected banks and their contents.

Store sufficient metadata to identify which bank sections originated from the same recording take.

If all the original bank sections are selected together during playback, the original recording must be reconstructed continuously and without an artificial silence, fade or gap between its sections.

Allow individual sections to be played independently when only their corresponding bank is selected.

For the initial version, if independently recorded banks are selected together, play their contents sequentially in A-B-C-D order, skipping unselected or empty banks.

Do not mix the selected banks simultaneously.

No polyphonic playback is required.

Capture the bank selection when a recording or playback operation begins. Prevent bank changes from corrupting an active operation.

Ignore or lock bank changes during recording. During Rpt and Rpt-Trg playback, finish the active sequence, then start the latest bank selection at the cycle boundary. A cycle is one pass through the current sequence. Selecting one recorded bank loops that bank. Trg plays the current selection once, and subsequent triggers use the latest selection.

Deselecting all banks during playback stops at the next active bank boundary. This boundary serves as the beat for this action. Reselecting a bank before the boundary cancels the pending stop.

## 6. Fixed audio sampling specifications

Model the audio sampling specifications after the Gemini DS-1224.

All recorded sample material must be stored at:

- Exactly 33,000 Hz.
- Exactly 12-bit signed PCM resolution.
- Two independent stereo channels.

These are fixed characteristics of the sampler.

Do not offer user-selectable sample rates, sample bit depths or mono/stereo sampling modes.

The Numark DM-1775 offered higher-fidelity sampling but was mono. This application intentionally uses the stereo, lower-resolution sound characteristics specified above.

The actual Windows audio device may run at 44.1 kHz, 48 kHz or another supported sample rate.

Keep the audio hardware sample rate independent of the internal sampler rate.

Implement proper streaming sample-rate conversion from the incoming hardware sample rate to the fixed internal sample rate.

Quantize incoming audio to signed 12-bit PCM values in the range -2048 to 2047, with appropriate clipping.

It is acceptable to store the 12-bit values in signed 16-bit containers for convenience and efficiency, provided the actual stored precision remains strictly 12-bit.

Preserve the stereo image and channel separation.

Do not simply apply a bitcrusher effect to unrestricted high-resolution sample memory during playback. The stored recording itself must conform to the sampler's fixed specifications.

Use suitable anti-alias filtering during recording sample-rate conversion.

Implement fractional-position playback resampling so the recorded samples can be played correctly at arbitrary device sample rates and pitch settings.

For the initial version, use deterministic quantization without dither.

Do not add artificial vinyl noise, tape noise, saturation, reverb, random crackling or other simulated vintage effects.

The vintage sound should primarily come from the actual sampling limitations.

## 7. Write and Play modes

The sampler has two mutually exclusive primary modes:

- Write
- Play

Provide two separate buttons rather than a single cycling switch.

These buttons must exist on the GUI and on the Launchpad X.

The currently selected mode must always be clearly indicated.

Start the application in Play mode by default.

### Write mode

Write mode prepares the sampler for recording from a live external stereo audio input.

The user selects one or more destination banks.

Pressing the multipurpose Transport button starts recording immediately.

There must be no countdown, automatic threshold trigger, beat synchronization or recording pre-roll.

Pressing Transport again manually ends the recording.

Recording must stop automatically as soon as the available selected memory has been filled.

The automatic recording stop must occur at the correct internal sample-frame boundary, even if that boundary falls in the middle of an audio processing block.

Do not permit a recording to exceed its allocated memory capacity.

Do not permit recording with zero selected banks.

Starting a recording with existing samples in selected banks must replace those samples rather than overdubbing them.

Unselected banks must remain unchanged.

A new take must never be mixed with the previous contents of the selected banks.

If the recording is stopped early, retain the actual valid recording and divide it as specified in the multi-bank recording section.

Switching from Write to Play during an active recording should safely finalize the recording.

Entering Write mode must stop any active sampler playback.

After recording stops, remain in Write mode so I can immediately redo the take if necessary.

Do not automatically switch to Play mode.

### Play mode

Play mode prevents recording and allows playback of the currently selected recorded sample banks.

The multipurpose Transport button operates according to the selected trigger mode.

If no selected bank contains audio, pressing Transport must do nothing audible.

The recording contents must remain intact when switching between Write and Play.

## 8. Multipurpose Transport button

Implement one primary Transport button.

It has different functions according to the selected Write or Play mode.

In Write mode:

- First press starts recording.
- Second press stops recording.
- Reaching the available sample-memory limit automatically stops recording.

In Play mode:

- Behavior depends on the currently selected trigger mode.

Treat Transport as a momentary button where the press event triggers the relevant action.

Releasing the button must not stop recording or playback.

Ignore duplicate release events and MIDI Note On messages with zero velocity as button presses.

Ensure that rapid repeated Transport presses are handled correctly.

The transport must respond with low latency suitable for rhythmic live performance.

## 9. Trigger modes

Provide exactly three primary trigger modes:

- Rpt-Trg
- Trg
- Rpt

Each mode must have its own dedicated selection button on the GUI and Launchpad X.

The modes are mutually exclusive.

### Rpt-Trg: Retriggering loop

Pressing Transport starts the currently selected sample or bank sequence in a continuous loop.

Every subsequent Transport press immediately retriggers the loop from its beginning.

Transport does not act as a stop button in this mode.

The loop continues indefinitely until explicitly stopped by another appropriate state change.

I must be able to stop the loop by temporarily switching to another trigger mode.

Implement this by stopping active loop playback when a different trigger mode is selected.

Switching back to Rpt-Trg must not automatically restart the loop. Another Transport press is required.

### Trg: Retriggering one-shot

Pressing Transport plays the currently selected sample or bank sequence once from its beginning.

When the end is reached, playback stops.

Pressing Transport again before playback finishes immediately restarts playback from the beginning.

Do not overlap multiple copies of the sample.

### Rpt: Toggling loop

The first Transport press starts a continuous loop.

The next Transport press stops the loop.

Another press starts the loop again from its beginning.

Do not retrigger the loop when the intention is to toggle it off.

As a general initial behavior, changing trigger modes during active playback should stop that playback and leave the newly selected mode ready for the next Transport press.

Implement these behaviors as an explicit, testable transport state machine.

## 10. Speed and pitch fader

Provide a combined Speed + Pitch fader.

The fader range is 50% to 100%.

Changing playback speed must also change the audible pitch naturally, like changing the playback speed of a vintage hardware sampler.

Do not implement independent pitch shifting, time stretching, key locking or master tempo.

The available pitch range must depend on the speed setting at which the sample was recorded.

Implement the following initial interpretation:

When recording begins, capture the current speed-fader setting as the recording reference speed.

Store this reference speed as metadata with the recorded sample and its bank sections.

Calculate the playback ratio as:

playbackRatio = currentSpeedSetting / recordingReferenceSpeed

Examples:

- Recorded at 100%, played at 100% = original pitch and speed.
- Recorded at 100%, played at 50% = half speed, one octave lower.
- Recorded at 50%, played at 50% = original pitch and speed.
- Recorded at 50%, played at 100% = double speed, one octave higher.
- Recorded at 75%, played at 75% = original pitch and speed.

This is the intended initial behavior, rather than a claim of exact historical hardware circuitry emulation.

Keep the internal sample-memory rate fixed at 33,000 Hz regardless of the recording reference speed.

Do not let the recording speed setting change the specified real-time recording capacity of each bank.

If multiple banks belonging to the same recording are selected, they share the same recording reference speed and must play continuously.

If independently recorded banks have different reference speeds, apply the correct reference speed to each bank during sequential playback.

Allow the speed fader to be adjusted during playback.

Use suitable interpolation and very short parameter smoothing to prevent unnecessary zipper noise.

Avoid adding substantial latency or sluggish response to the pitch control.

Capture the reference speed at recording start and do not modify it if the fader is moved during the recording.

Default the speed fader to 100%.

## 11. Volume fader

Provide a dedicated sampler playback volume fader.

It must be controllable from both the GUI and Launchpad X.

It must range from silence to unity output gain.

The volume fader controls sampler playback output, not recording input gain.

Recording audio levels must not be affected by changes to the playback volume fader.

Smooth gain changes to prevent unnecessary clicks.

Use a suitable audio-oriented fader curve.

Ensure that the minimum setting produces complete silence.

## 12. External audio routing

The sampler is intended to receive live stereo audio from an external DJ application.

My primary DJ application will be VirtualDJ 2026.

I intend to use VirtualDJ with a custom keyboard and mouse mapping inspired by the Serato Play extension.

The sampler does not need to implement the DJ application's keyboard mapping or integrate directly into VirtualDJ.

It must work with ordinary Windows audio routing and virtual audio devices.

Support selectable stereo audio input and output devices.

Prioritize Windows Audio/WASAPI shared mode.

The sampler must be able to receive stereo audio from one virtual audio input device while sending its output to a different playback device.

Support routing through VB-Audio Virtual Cable and Voicemeeter Banana.

Example basic routing:

VirtualDJ master output → CABLE Input → CABLE Output → sampler input → sampler output → external audio device or recorder.

Example advanced routing:

VirtualDJ output → Voicemeeter VAIO.

Voicemeeter B1 recording endpoint → sampler input.

Sampler output → Voicemeeter AUX Input.

Voicemeeter B2 recording endpoint → external recording application.

The application must not automatically pass the input signal through to its output.

By default, its output contains only the sampler's playback signal.

This is essential because I want to capture my live sampler performance independently of the original DJ audio.

Provide input and output meters.

Provide an audio settings panel using JUCE audio device management.

Allow selection of audio device type, input device, output device, stereo channels, device sample rate and buffer size.

Handle audio-device initialization errors gracefully.

Do not force the external audio device to operate at 33 kHz.

Persist device settings between sessions where practical.

Do not require VirtualDJ or the Launchpad to be connected merely to start the application.

## 13. No internal overdubbing

Do not implement sample overdubbing.

Do not implement internal multitrack recording, a timeline, a song arranger, an internal mixer for multiple sampler performances, track bouncing or automatic layering.

Each recording take replaces the selected sample-bank contents.

The application is specifically intended for live sampling and live playback over the entire course of a song.

If I want to overdub additional sampler performances, I will use an external multitrack recorder and perform each additional layer manually.

This constraint is an intentional part of the vintage sampler workflow.

## 14. Intended live performance workflow

The complete workflow must be:

1. Launch VirtualDJ 2026 or another external DJ application.
2. Cue up a track in the DJ application.
3. Route the DJ application's stereo output into the sampler application.
4. Select the desired sample-memory duration: 4, 8 or 12 seconds.
5. Switch the sampler into Write mode.
6. Select any combination of banks A, B, C and D.
7. Adjust the Speed + Pitch fader to establish the desired recording reference speed.
8. Press Transport to begin recording the incoming audio.
9. Recording stops automatically when the selected banks' combined recording capacity is exhausted, or manually when Transport is pressed again.
10. Remain in Write mode to redo the take if necessary.
11. Switch to Play mode when satisfied with the recording.
12. Select the desired sample banks and trigger mode.
13. Route the sampler's audio output to an external recorder, audio interface or virtual audio bus.
14. Perform the sample live over the entire course of the song using the Transport button, bank buttons, speed fader, volume fader and trigger-mode buttons.
15. If additional overdub layers are desired, repeat the live performance process using an external multitrack recorder.

The Launchpad X must eventually support this performance workflow without requiring me to look at or interact with the GUI, once audio routing and MIDI devices have been configured.

## 15. MIDI control architecture

Every performance function must be controllable by MIDI.

The core MIDI functionality must not depend on the GUI being visible.

Provide a generic MIDI control layer and a dedicated Novation Launchpad X integration layer.

All GUI and MIDI controls must invoke the same sampler commands and operate on the same authoritative sampler state.

Do not duplicate transport or bank-management logic inside MIDI or GUI handlers.

At minimum, MIDI must control:

- Speed + Pitch fader.
- Volume fader.
- Multipurpose Transport button.
- Write mode.
- Play mode.
- Bank A toggle.
- Bank B toggle.
- Bank C toggle.
- Bank D toggle.
- Rpt-Trg trigger mode.
- Trg trigger mode.
- Rpt trigger mode.
- 4-second memory mode.
- 8-second memory mode.
- 12-second memory mode.
- Memory-change confirmation and cancellation.

Provide generic MIDI CC support for continuous speed and volume values, even though the Launchpad X initially uses pad-based faders.

Keep MIDI mappings centralized and easy to change.

Support selectable MIDI input and MIDI output devices.

Handle device disconnection and reconnection gracefully.

Avoid MIDI feedback loops.

Do not assume that Windows always assigns identical device names or identifiers to a connected Launchpad.

## 16. Novation Launchpad X Programmer Mode

The primary physical control surface is my Novation Launchpad X.

Implement a custom control surface using its actual Programmer Mode, not merely a static Custom Mode created in Novation Components.

Consult the official Novation Launchpad X Programmer's Reference Guide and verify every MIDI message, device identifier, note number, CC number, SysEx command and LED color value before relying on it.

Official resources:

https://downloads.novationmusic.com/novation/launchpad-mk3/launchpad-x

https://userguides.novationmusic.com/hc/en-gb/articles/24001493769746-About-the-Launchpad-X-programmer-s-reference-guide

Use the appropriate Launchpad MIDI interface rather than the DAW interface for Programmer Mode operations.

Support entering Programmer Mode through the officially documented SysEx command.

Provide an option to restore the Launchpad to its normal mode when closing the application or disconnecting the controller.

Implement host-controlled LED feedback.

Do not rely on the Launchpad's internal pad lighting as the primary indication of sampler state.

The application must maintain an authoritative representation of the LED state.

On initial connection and reconnection, transmit a full LED-state refresh.

During normal operation, update LEDs only when necessary.

Rate-limit progress and meter LED updates so the MIDI connection is not flooded.

Do not send LED messages directly from the real-time audio callback.

Disable or account for unwanted velocity-sensitive behavior when interpreting button presses.

The application should respond to pad presses rather than velocity or aftertouch for ordinary button actions.

## 17. Proposed Launchpad X layout

Use the following initial layout as a configurable starting point.

Define grid coordinates clearly in code and documentation.

For the 8-by-8 main grid, define row 1 as the bottom row, row 8 as the top row, column 1 as the leftmost column and column 8 as the rightmost column.

Use the official Programmer Mode coordinate-to-MIDI mapping.

### Speed fader

Use column 1 of the main grid.

All eight pads form one vertical virtual fader.

The bottom pad represents 50%.

The top pad represents 100%.

The intermediate pads represent evenly spaced values.

Use blue LEDs to show the current fader position.

Illuminate a bar extending from the bottom to the selected position.

### Volume fader

Use column 8 of the main grid.

All eight pads form one vertical virtual fader.

The bottom pad represents silence.

The top pad represents maximum volume.

Use green LEDs to show the current volume.

### Bank buttons

Use row 7, columns 3 through 6, for banks A, B, C and D.

Each bank button independently toggles its corresponding bank.

Use row 5, columns 3 through 6, as additional bank-content and activity indicators.

### Trigger modes

Use row 4, columns 3 through 5:

- Column 3: Rpt-Trg.
- Column 4: Trg.
- Column 5: Rpt.

### Transport

Use row 1, column 5, as the primary multipurpose Transport button.

### Top-row buttons

Use the top physical control-button row:

- Button 1: Write.
- Button 2: Play.
- Button 4: 4-second memory.
- Button 5: 8-second memory.
- Button 6: 12-second memory.

Use appropriate unused buttons for memory-change confirmation and cancellation.

Use remaining available main-grid pads for recording and playback progress indications where practical.

Reserve unused controls for future expansion.

Do not assign unrelated functionality just to fill the entire grid.

The layout is provisional and should be easy to revise later without changing the sampler engine.

## 18. Launchpad LED feedback

The LED feedback must be sufficient to operate the sampler without looking at the GUI.

Implement distinct indications for the following states:

- Write mode selected.
- Play mode selected.
- Transport ready.
- Recording active.
- Recording stopped.
- Playback active.
- Playback stopped.
- Selected sample banks.
- Unselected sample banks.
- Empty sample banks.
- Sample banks containing recorded audio.
- Bank currently recording or playing.
- Selected trigger mode.
- Selected memory-duration mode.
- Current speed-fader position.
- Current volume-fader position.
- Recording progress.
- Playback progress.
- Pending destructive memory-change confirmation.
- Recoverable errors or invalid actions where appropriate.

Suggested color scheme:

- Red for Write mode and recording.
- Green for Play mode and playback.
- Amber for sample-bank selection and sample-memory duration.
- Purple for trigger modes.
- Blue for the speed fader.
- Green for the volume fader.
- White for an available but inactive Transport button.
- Dim colors for available but inactive controls.

Use brightness, flashing and pulsing to distinguish different conditions that use the same color.

Use the official Launchpad palette or documented RGB SysEx messages.

Do not guess palette indexes.

Do not create excessive distracting animations.

Recording and playback progress must be updated from the actual engine position, not an independent GUI timer that estimates the sample position.

When a recording automatically reaches its memory limit, the LED state must automatically reflect that recording has stopped.

All changes made in the GUI must be reflected on the Launchpad, and all changes made on the Launchpad must be reflected in the GUI.

## 19. GUI requirements

The initial GUI should be simple, functional and suitable for debugging.

Prioritize the audio engine and performance behavior before spending substantial time on visual design.

The eventual GUI should resemble a dedicated 1990s DJ hardware sampler or rackmount sampler.

I want a restrained, retro hardware-inspired aesthetic rather than a conventional modern DAW interface.

Include:

- Four prominent sample-bank toggle buttons labeled A, B, C and D.
- Clear bank-content indicators.
- Write and Play buttons.
- One prominent Transport button.
- Rpt-Trg, Trg and Rpt selection buttons.
- Speed + Pitch fader.
- Volume fader.
- 4-, 8- and 12-second memory selectors.
- Available recording-time display.
- Recorded sample-duration display.
- Current transport state.
- Recording progress indicator.
- Playback progress indicator.
- Stereo input and output level meters.
- Audio device settings.
- MIDI device settings.
- Launchpad connection status.
- Programmer Mode status.

Use a custom JUCE LookAndFeel later for visual polish.

Do not spend the first development session making an elaborate graphical skin.

Do not introduce large waveform editors, piano rolls, sequencers, file browsers or other unrelated DAW-style features.

## 20. Real-time audio engineering requirements

Treat this as a real-time performance application.

The audio callback must remain deterministic and efficient.

Avoid the following inside the real-time audio callback:

- Dynamic memory allocations.
- Blocking locks and mutex waits.
- File operations.
- Network operations.
- Console logging.
- GUI updates.
- MIDI LED transmissions.
- Slow or unpredictable operations.

Use preallocated buffers.

Use suitable real-time-safe communication between the GUI, MIDI input handling and the audio engine.

Prefer a straightforward, explicitly documented thread-ownership model.

Use atomics, fixed-capacity queues or other appropriate real-time-safe techniques.

Avoid unsafe assumptions about which thread owns mutable sampler data.

Use a thread-safe engine-state snapshot for GUI and MIDI LED rendering.

Ensure recording finalization and multi-bank partitioning cannot interfere with active audio processing.

Maintain correct audio output when no samples are playing.

Prevent stale audio buffers, out-of-bounds reads, numerical overflow, NaN propagation and data races.

Handle audio device sample-rate changes and restarts safely.

Implement very short de-clicking ramps at abrupt starts, stops or retriggers when appropriate, without significantly softening the transient or changing the intended performance timing.

Do not add gaps or fades between consecutive sections of the same recording.

Do not add audible pauses when retriggering.

Do not make seamless loop-boundary crossfading mandatory, since the natural loop boundary is part of the vintage sampler behavior.

Performance responsiveness is more important than elaborate DSP.

## 21. Suggested architecture

Organize the code into logical modules such as:

- SamplerEngine
- SampleMemory
- SampleBank
- SampleConverter
- TransportController
- SamplerState
- AudioDeviceController
- MidiController
- MidiMapping
- LaunchpadX
- MainComponent
- SamplerPanel
- SamplerLookAndFeel
- AudioSettingsPanel

Use separate header and implementation files where appropriate.

Keep the sampler engine independent of GUI rendering.

Where practical, keep the core sample-memory and transport logic independent of physical audio and MIDI devices so it can be tested offline.

Use explicit enum classes for Write/Play modes, trigger modes and transport states.

Centralize constants for:

- Internal sample rate.
- Bit depth.
- Channel count.
- Number of banks.
- Available memory durations.
- Speed-fader range.
- MIDI mappings.
- LED palette values.

Avoid scattering magic numbers throughout the codebase.

Do not create unnecessary abstractions or overengineer the project.

## 22. Automated testing

Create automated tests for core engine behavior.

Tests must be runnable without a Launchpad X, VirtualDJ or physical audio interface.

At minimum, test:

1. All three sample-memory durations.
2. Every possible bank-selection combination.
3. Recording-capacity calculations.
4. Rejection of zero selected banks.
5. Automatic stopping at exact sample-frame limits.
6. Manual early recording termination.
7. Correct equal partitioning of two-, three- and four-bank recordings.
8. Correct distribution of remainder frames.
9. Nonconsecutive bank selection.
10. Preservation of unselected banks.
11. Replacement recording without overdubbing.
12. Stereo channel independence.
13. Signed 12-bit quantization and clipping.
14. Input sample-rate conversion to 33,000 Hz.
15. Continuous playback across sections of the same recording.
16. Playback of individual bank sections.
17. Sequential playback of independently recorded banks.
18. Rpt-Trg loop retriggering.
19. Trg one-shot retriggering.
20. Rpt loop toggling.
21. Stopping loops by changing trigger modes.
22. Write/Play mode transitions.
23. Recording-speed reference behavior.
24. Playback-speed ratio calculations.
25. Volume fader behavior.
26. MIDI Note On, Note Off and zero-velocity handling.
27. Launchpad coordinate mapping.
28. LED-state generation.
29. Changing audio block sizes.
30. Safe device restart behavior where testable.

Use synthetic audio signals and predictable test data rather than relying on external music files.

Document any hardware-dependent tests that require my physical Launchpad X or installed virtual audio devices.

Do not claim physical hardware testing was completed unless it actually occurred.

## 23. Persistence

For the initial version, sample memory may be volatile, like a dedicated vintage hardware sampler.

Do not require a project file or sample-library system.

Persist useful application configuration such as:

- Audio device configuration.
- MIDI input and output devices.
- Window dimensions.
- Last selected memory-duration mode.
- Configurable MIDI mapping, if implemented.

Do not automatically restore active playback or recording when reopening the application.

Start in a safe idle state.

## 24. Development phases

Develop the project in the following general order.

### Phase 1: Buildable application foundation

Inspect the local development environment.

Determine the installed CMake version, Git version, Visual Studio installation and supported generators.

Initialize the Git repository if necessary.

Create the project directory structure.

Create CMakeLists.txt, CMakePresets.json and .gitignore.

Integrate a pinned stable JUCE release.

Create a minimal standalone JUCE application.

Configure and compile it successfully.

Create an initial README containing exact build instructions.

### Phase 2: Core sampler engine

Implement the fixed four-bank sample-memory model.

Implement recording-capacity calculations.

Implement stereo sample conversion and 12-bit quantization.

Implement multi-bank recording and finalization.

Implement variable-speed playback with recording reference-speed metadata.

Add and run automated engine tests.

### Phase 3: Transport and audio integration

Implement Write and Play modes.

Implement the multipurpose Transport button.

Implement all three trigger modes.

Connect the sampler engine to JUCE's real-time audio processing and audio device management.

Verify recording and playback using synthetic or controlled test signals.

### Phase 4: Functional graphical interface

Implement all primary sampler controls and indicators.

Implement input/output meters.

Implement audio settings and MIDI settings.

Ensure GUI controls communicate with the same authoritative sampler engine.

### Phase 5: MIDI and Launchpad X

Implement generic MIDI commands.

Implement Launchpad X Programmer Mode.

Implement the provisional physical control layout.

Implement host-controlled LEDs and state synchronization.

Add offline MIDI-message and LED-state tests.

Prepare a manual physical-hardware test procedure.

### Phase 6: Stability and performance

Test repeated recording and playback.

Test rapid retriggering.

Test changing pitch during playback.

Test audio and MIDI disconnections.

Test long-running sessions and buffer-boundary edge cases.

Review the implementation for real-time thread-safety problems.

Build Debug and Release versions.

### Phase 7: GUI refinement

Once the core application is working, refine the GUI into a visually convincing vintage DJ performance sampler.

Keep visual changes separate from the underlying sampler behavior.

## 25. Documentation, version management and collaborative development workflow

Maintain a complete, coherent project codebase throughout development.

Because I am using ChatGPT Work rather than Codex, you cannot directly edit my local project directory.

Use the following workflow for every significant development revision:

1. Inspect the latest available project source files.
2. Review the current implementation status and any compiler errors, test results or hardware feedback I provide.
3. Make the necessary additions, corrections and improvements.
4. Generate the actual updated source files.
5. Package the complete current project into a downloadable ZIP archive.
6. Provide exact instructions for extracting, building and testing the revision on Windows.
7. Describe the expected behavior so I know what to verify.
8. Tell me which logs, screenshots or test results to provide next.

Use versioned archive names, for example:

- PerformanceSampler_v0.1.0.zip
- PerformanceSampler_v0.1.1.zip
- PerformanceSampler_v0.2.0.zip
- PerformanceSampler_v0.3.0.zip

Every full project archive must include the complete current source tree, not only newly modified files.

Do not include unnecessary build artifacts, CMake caches, downloaded JUCE dependencies, Git repository internals or temporary files in the downloadable archives.

Preserve the project directory structure.

Clearly identify files that have been added, modified, renamed or removed.

If a new revision requires deleting obsolete files from my local project directory, explicitly tell me which files to remove.

Do not assume that extracting a new archive automatically deletes files from older revisions.

Keep the following documentation files up to date:

- README.md
- AGENTS.md
- CHANGELOG.md
- PROJECT_STATUS.md
- Docs/SPECIFICATION.md
- Docs/MIDI_MAPPING.md
- Docs/AUDIO_ROUTING.md

AGENTS.md should contain the important long-term development rules for the repository, so that I can eventually transfer this project into Codex without losing development context.

PROJECT_STATUS.md should contain:

- Current project version.
- Implemented features.
- Incomplete features.
- Known bugs.
- Technical assumptions.
- Verified build results.
- Verified automated test results.
- Hardware testing status.
- Important architectural decisions.
- The next recommended development task.

Distinguish clearly between functionality that has been implemented, functionality that has been tested in your environment, functionality that I have successfully tested on Windows and functionality that remains unverified.

If your workspace no longer contains the current version of the source code, ask me to upload the latest project ZIP archive rather than attempting to reconstruct the entire project from conversation history.

Preserve functioning code whenever possible.

Do not repeatedly rewrite existing systems without a clear technical reason.

When fixing compiler errors, investigate their actual causes rather than removing required functionality to make compilation succeed.

Do not leave important required features as undisclosed placeholders.

When a minor detail is ambiguous, choose a sensible, conservative and reversible default, document the assumption and continue development.

Only ask me a question when the missing information genuinely prevents meaningful development or risks a major unwanted architectural change.

Provide Git checkpoint commands after major successful development milestones, but do not require a GitHub account or a remote repository.

The project must remain suitable for completely local development.

When I eventually gain access to Codex, the complete source tree, AGENTS.md, PROJECT_STATUS.md and other documentation should allow development to continue without starting over.

## 26. Scope restrictions

Do not expand the application into a conventional DAW.

Do not add:

- Internal overdubbing.
- Multitrack editing.
- BPM detection.
- Beat synchronization.
- Time stretching.
- Independent pitch shifting.
- Key locking.
- Polyphonic sample playback.
- Automatic looping by musical bars.
- Cloud services.
- User accounts.
- Subscription systems.
- Sample marketplaces.
- Unnecessary plugin hosting.
- Artificial vintage noise effects.

Maintain the intentionally simple vintage hardware-inspired workflow.

## 27. Begin implementation immediately

Your first response must not consist solely of a development plan, recommendations, example code or instructions telling me to create the project files myself.

Use your available code-execution and file-creation capabilities to begin developing the actual application immediately.

Create the initial project source tree and all necessary project files.

For the first development milestone, implement a meaningful, self-contained foundation that includes:

- A complete CMake-based JUCE standalone application project.
- A pinned stable JUCE dependency using FetchContent.
- A functional application entry point.
- A basic JUCE application window.
- The fundamental sampler engine architecture.
- The fixed four-bank sample-memory model.
- The 4-, 8- and 12-second memory configurations.
- Bank-selection and recording-capacity calculations.
- The foundation of the Write/Play and trigger-mode state machines.
- The fixed 33,000 Hz, 12-bit stereo sample format.
- Automated tests for the initial core functionality.
- Beginner-friendly PowerShell build and test scripts.
- The documentation files specified in this prompt.

Implement as much additional core sampler functionality as is reasonably achievable without compromising code quality or introducing an excessively large untested implementation.

Prioritize creating a buildable and testable foundation over creating an elaborate GUI.

Use your own execution environment to perform any available source validation, offline compilation or automated testing that is genuinely supported.

Where practical, design the core sampler engine and its tests so that they can be compiled independently of the JUCE graphical application and Windows-specific audio or MIDI hardware.

Do not assume that Linux or cloud-environment compilation proves that the Windows application will compile successfully.

If downloading JUCE or compiling the complete application is not possible in your environment, still create the actual source files and project configuration so I can attempt compilation locally.

Package the initial implementation into a downloadable archive named:

PerformanceSampler_v0.1.0.zip

The archive must contain the complete project structure, ready to extract into my local project directory.

Do not just display source files in Markdown code blocks. Deliver the actual downloadable files.

At the end of the initial development session, provide:

1. The downloadable ZIP archive.
2. A summary of functionality actually implemented.
3. The project directory structure.
4. Exact Windows PowerShell commands for extracting, configuring, compiling and testing the application.
5. The expected successful build output.
6. The expected executable location.
7. Instructions for locating and uploading error logs if compilation fails.
8. Instructions for manually testing any functionality that is available in this initial version.
9. Any known limitations, unverified behavior or incomplete features.
10. The next development milestone.

Do not claim successful compilation or testing without having verified the actual results.

Do not require the physical Launchpad X, VirtualDJ or virtual audio devices to be connected for the initial compilation and offline tests.

I will perform Windows-specific compilation and physical hardware testing and report the results to you.

We will develop the application incrementally, using complete downloadable project revisions and local testing feedback.

The objective is to produce the same functioning, maintainable standalone vintage DJ performance sampler described in the preceding specifications.

Begin creating the actual project files now.
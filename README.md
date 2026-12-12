# PerformanceSampler v0.8.0

PerformanceSampler is a standalone Windows x64 DJ sampler. The rack-style performance panel includes bank durations, activity lights, stereo meters, and speed and volume faders. This revision adds a second Launchpad X page for TapeDAW 1.5.0.

## Windows setup

1. In Visual Studio Installer, install Visual Studio 2026 or 2022 with **Desktop development with C++**, the x64 C++ tools, and a Windows SDK.
2. Install CMake and Git for Windows and add both to PATH. Use CMake 4.2 or newer with Visual Studio 2026. Visual Studio 2022 requires CMake 3.22 or newer for this project.
3. Download the ZIP to Downloads. Open Windows PowerShell and run the following commands. If you already have an earlier revision, extract over that tree with `-Force` to keep your local repository.

```powershell
$zip = Join-Path $env:USERPROFILE 'Downloads\PerformanceSampler_v0.8.0.zip'
Expand-Archive -LiteralPath $zip -DestinationPath 'C:\Development\PerformanceSampler' -Force
Set-Location 'C:\Development\PerformanceSampler'
cmake --version
git --version
cmake --help | Select-String 'Visual Studio (18 2026|17 2022)'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
& $vswhere -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Configuration Debug -Log
```

The first configure fetches JUCE from GitHub. Wait for the final `Built build\...\PerformanceSampler.exe` line. Then run:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\test.ps1 -Configuration Debug -Log
```

CTest should report `1/1` passed and `100% tests passed`. The CTest entry groups several checks in one executable. The final build line prints the executable path. For Visual Studio 2026:

```powershell
.\build\vs2026\PerformanceSampler_artefacts\Debug\PerformanceSampler.exe
```

For Visual Studio 2022 use `vs2022` in that path. Substitute `Release` in both script commands and the executable path for a Release build. If you have built with both generators, pass `-Preset vs2026` or `-Preset vs2022` to the test script. The separate PowerShell process scopes the script execution policy setting to that invocation.

## ASIO setup and smoke test

Start Voicemeeter Banana before opening the sampler. In **Audio settings**, change the device type to **ASIO** and select **Voicemeeter AUX Virtual ASIO**. Select the first stereo input and output pairs. Use the routing in [Docs/AUDIO_ROUTING.md](Docs/AUDIO_ROUTING.md) to feed the sampler from B2 and monitor the returning AUX strip without feeding it back into B2. JUCE bundles the ASIO headers. The installed Voicemeeter or hardware driver supplies the runtime device.

Record a one-second take at the driver’s current rate and buffer size. Play it back, rapidly retrigger it, and verify separation of input and playback. If the driver exposes buffer-size changes, repeat at 256 and 128 samples. If the fields are unavailable, check Voicemeeter or the hardware driver control panel for the available settings. Switch back to **Windows Audio** and check that the take is still available after the device restarts.

## General Windows smoke test

- Connect or select a working audio device in Audio settings. With no banks selected, available recording time starts at 0.0 seconds.
- In 4 seconds mode select A and C. The display should read 2.0 seconds.
- Select 8 seconds and then 12 seconds with A and C still selected. Expect 4.0 seconds and 6.0 seconds, respectively.
- Select B and D too. Expect 12.0 seconds. Deselect all four and expect 0.0 seconds.
- Close the app, relaunch it, and check the default 4-second mode and empty selection.

For the live smoke test, use a stereo source feeding the selected input. In **Audio settings**, choose **Windows Audio** (WASAPI shared mode), select the input and output, and enable a stereo pair in each direction. Start at 48 kHz with a 256- or 512-frame buffer if offered.

1. Select 4 seconds and bank A. Choose **Write** and press **Transport** while the source is playing. The app output stays silent. The recording stops after one second, A shows Recorded, and Write stays selected.
2. Choose **Play** and **Trg**, then press **Transport**. Expect a one-shot. Press Transport during playback to restart it. For an audible stereo check, use source audio that differs between left and right.
3. In **Rpt**, press Transport twice to start and stop a loop. In **Rpt-Trg**, each press restarts the loop. Select another trigger mode to stop it.
4. Repeat with A and C selected, stopping a take early with Transport. In Play, trigger A and C together, then trigger each section alone. The two sections together should reproduce the take without a gap at the split.
5. Try 50% speed during playback of a take recorded at 100%. The sample should run at half speed and sound an octave lower. Zero playback volume should silence it.
6. While idle, try changing memory duration with a recording present. Cancel first and verify the bank stays recorded. Repeat and confirm to clear the banks.
7. Change the device buffer size or rate if supported. Check that playback stops, existing bank recordings survive, and you can trigger them again. Try recording at 44.1 kHz as well as 48 kHz where available.

The window can open without a working device. Use Audio settings to recover. The performance controls enable when the audio stream starts. Launchpad X and VirtualDJ are optional for this audio smoke test. Use a separate monitoring destination for the sampler output when testing with a virtual cable.

## Live bank-switching smoke test

In 4-second memory mode, record a four-second phrase with four evenly timed, distinct beats across A–D. Start **Rpt** or **Rpt-Trg** with all four banks on. During playback, turn off B and C. The current A–B–C–D pass finishes, then A–D loops. While A–D is running, leave only D selected. The current A–D pass finishes before D starts repeating alone.

Turn all banks off during a pass. Playback stops after the bank currently playing, even if the rest of the sequence has more banks. The recording's bank divisions supply that timing, so a phrase cut between beats will switch at those cuts. Reselecting a bank before the stop boundary cancels the pending stop.

## Meters, progress, and saved audio setup

- Play audio into the selected input while idle. The input L/R meters should respond and the playback meters should remain quiet. Record and trigger the take, then confirm that the playback meters follow playback volume.
- The bar tracks filled recording capacity in Write. In Play it shows the current bank and source position within the active sequence. It resets on a loop, retrigger, or stop. Change bank selection during a loop to check that the bar continues through the active cycle before switching sequences.
- Set a different device type, stereo pair, rate, or buffer in Audio settings. Close the app and reopen it. Check that the setup is restored, including ASIO when selected. On Windows the file is `%APPDATA%\PerformanceSampler\audio-settings.xml`. JUCE tries default audio if the saved device cannot open. Sample banks are kept in memory for the current run.
- With a sustained sound at a low monitoring level, move the volume and speed controls during playback. Try manual retriggers and stops. Volume and speed glide over up to about 8 ms, and transport fades take about 2 ms. Check the loop and automatic bank-switch smoke test again.

## MIDI and Launchpad X

Use the MIDI input and output selectors at the bottom of the window. For a Launchpad X, choose the MIDI ports in both directions and enable **Launchpad X**. For a generic controller, choose its input and leave Launchpad X unchecked. **Custom** selects PerformanceSampler and **Capture MIDI** selects TapeDAW 1.5.0. See [the pad map and bridge setup](Docs/MIDI_MAPPING.md) for virtual ports and the relocated confirmation buttons.

## Rack panel smoke test

- Make a one-second take in bank A. Check that A shows the captured duration, empty banks show **EMPTY**, and the amber recording-time display follows the bank selection and memory mode.
- Start a loop and deselect a currently playing bank while another bank is selected. Its activity lamp remains green until playback leaves that bank. The outline indicates bank selection.
- Check that Write, Play, and the three trigger modes are identifiable by their text and state lights. Try both on-screen faders and the matching Launchpad faders.
- Resize the window and check that the faders, meters, MIDI selectors, and memory confirmation remain usable. If audio setup fails, use **Audio settings** in the header.

## Diagnostics and cleanup

Upload `logs\build-Debug.txt` for a build failure and `logs\test-Debug.txt` for a test failure. Release logs use `Release` in the filename. If the build fails before creating a log, copy the terminal output including the CMake and Visual Studio checks. Include which configuration and generator you used.

Preview cleanup with `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\clean.ps1 -WhatIf`. Remove `-WhatIf` to clean generated Visual Studio build directories. If configuration failed before producing a recognized CMake cache, the script leaves the partial directory in place and prints its path.

After a successful build and smoke test, optionally make a local Git checkpoint. Skip `git init` if you already have a repository.

```powershell
git init
git add .
git commit -m "Add TapeDAW Launchpad page"
git tag v0.8.0
```

## Offline core build

For a build with any supported C++17 toolchain without JUCE, run:

```text
cmake -S . -B build/core -DPERFORMANCE_SAMPLER_BUILD_APP=OFF
cmake --build build/core --config Debug
ctest --test-dir build/core -C Debug --output-on-failure --no-tests=error
```

## Dependencies and licensing

The project pins JUCE 8.0.18-security through FetchContent. The tagged source specifies CMake 3.22, C++17 and Visual Studio 2019 as upstream minima. This project's Windows scripts target Visual Studio 2022 and 2026. JUCE modules are dual-licensed under AGPLv3 or the applicable commercial JUCE 8 terms. Review the terms before distribution.

[Tagged JUCE README](https://github.com/juce-framework/JUCE/blob/8.0.18-security/README.md) · [Tagged JUCE licensing terms](https://github.com/juce-framework/JUCE/blob/8.0.18-security/LICENSE.md) · [CMake Visual Studio 2026 generator](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html)

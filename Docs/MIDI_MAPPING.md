# MIDI mapping

In the sampler, choose MIDI input and output, then enable **Launchpad X**. Choose the Launchpad's MIDI ports, normally the second interface on Windows. Keep **Restore Live Mode** enabled if you want normal operation when the app closes or you change outputs. An unplugged device cannot receive the restore command. The app remembers these choices, checks for the device about once a second, and refreshes the LEDs when it reconnects. If Windows changes both the name and identifier, select the new port manually.

Grid coordinates count rows from bottom to top and columns from left to right. Device-specific control pads use Note On messages. Top and right-side controls use CC. The generic MIDI input accepts the corresponding notes for all buttons and accepts CC 20 and CC 21 as continuous faders on channels 1–15. Note Off, velocity-zero Note On, and aftertouch do not trigger actions.

| Control | Launchpad X | Generic MIDI |
| --- | --- | --- |
| Speed + pitch | Column 1, 50–100% | CC 20 |
| Volume | Column 8, silence to unity | CC 21 |
| Banks A–D | Row 7, columns 3–6 | Notes 73–76 |
| Bank status | Row 5, columns 3–6 | |
| Rpt-Trg, Trg, Rpt | Row 4, columns 3–5 | Notes 43–45 |
| Transport | Row 1, column 5 | Note 15 |
| Write, Play | Top buttons 1 and 2 | Notes 91, 92 |
| 4, 8, 12 seconds | Top buttons 4, 5, 6 | Notes 94–96 |
| Confirm, cancel memory change | Right-edge buttons 1 and 2 from the top | Notes 97, 98 |
| Progress | Row 3, columns 2–7 | |

Recording is red and playback green. Amber bank buttons show selection. Below them, white shows recorded material, dim white shows empty banks, and red/green shows activity. A memory change that would erase recordings lights Confirm and Cancel. Tap Cancel to keep the take or Confirm to clear the banks. The transport pad turns amber on a device or command error. It briefly dims in red/green after a stop.

## TapeDAW page

**Custom** selects the sampler. **Capture MIDI** selects TapeDAW. Sampler recording and playback continue while TapeDAW is selected.

Create two distinct virtual ports in loopMIDI. Select **TapeDAW Controls** as the sampler's **TapeDAW controls out** and TapeDAW's input. Select **TapeDAW LEDs** as TapeDAW's output and the sampler's **TapeDAW LEDs in**. Enable **Launchpad bridge (channel 16)** in TapeDAW 1.5.0. Select the physical Launchpad input/output pair only in PerformanceSampler. The sampler consumes the physical channel 1 messages locally on its page and forwards presses as channel 16 pulses on the TapeDAW page. TapeDAW returns colour state over the LED port. When you switch pages, the sampler redraws the Launchpad from the new page's state.

## Hardware smoke test

1. Select both MIDI ports and enable Launchpad X. Check that the grid initializes and the GUI reports Programmer Mode when the unit answers.
2. Record a short stereo take using the pads. Play it in Rpt and change the selected banks mid-cycle. Check stop behaviour and the current bank/progress indicators.
3. Move both pad faders, then move both GUI faders. Check that the GUI and LEDs follow both directions.
4. Request another duration with material recorded. Cancel first, then request again and confirm. Test the same controls from the GUI.
5. Configure the TapeDAW bridge. While audio is playing in both apps, switch pages repeatedly. Verify the physical LEDs update and each pad controls only the app on the selected page.
6. Unplug and reconnect. Check that the selected port is recovered and LEDs redraw. Close the app with Restore Live Mode enabled and check that the connected controller leaves Programmer Mode.

[Novation Launchpad X Programmer's Reference Guide](https://userguides.novationmusic.com/hc/en-gb/articles/24001493769746-About-the-Launchpad-X-programmer-s-reference-guide)

# Audio routing

PerformanceSampler converts incoming stereo audio to 33 kHz internally. The selected device can run at its normal sample rate.

## Voicemeeter Banana over ASIO

1. Start Voicemeeter Banana and select your listening device at **A1**.
2. Send the DJ app to **Voicemeeter Input (VAIO)**. On the VAIO strip, turn on **B2** to feed the sampler. Turn on **A1** there if you also want to hear the original DJ audio.
3. In the sampler's **Audio settings**, choose **ASIO** and **Voicemeeter AUX Virtual ASIO**. Enable the first stereo input and output pairs. This driver reads from **B2** and sends the sampler output to the **AUX** virtual input strip.
4. On the AUX strip, enable **A1** to hear the sampler and leave **B2** off to keep the sampler output out of its own input. To send sampler playback alone to an external recorder, enable **B1** on the AUX strip, leave **B1** off on the DJ strip, and select the **B1** recording endpoint in the recorder. Keep any other strips you want excluded off B1 too.

Start with the current working Voicemeeter buffer and sample rate. Then try a smaller supported buffer and listen for glitches during recording and rapid retriggering. The virtual driver and Voicemeeter's A1 output both contribute to what you hear.

[Voicemeeter Banana User Manual, Virtual ASIO routing](https://vb-audio.com/Voicemeeter/VoicemeeterBanana_UserManual.pdf#page=19)

## Audio interface over ASIO

Install the interface manufacturer's ASIO driver, then select it in the sampler. Select the interface's stereo input and output pairs and choose a buffer the driver supports. JUCE opens one ASIO device for both directions. For a setup with separate Windows input and output devices, use WASAPI.

## WASAPI shared mode

Choose **Windows Audio**, then the stereo input and separate output endpoints. The Virtual Cable route is VirtualDJ master output → CABLE Input → CABLE Output → sampler input. With Voicemeeter you can send the DJ output to VAIO, take the sampler input from B1, return sampler output to AUX, and take B2 into the recorder. Keep the sampler return off the bus feeding its input.

## Verify routing

Check left and right independently. Verify silent sampler output while idle with incoming music, playback-only output while triggered, and correct record durations. After changing the device or buffer size, verify that the sampler goes idle and its recorded banks are ready to retrigger.

# PerformanceSampler repository instructions

- Read Docs/SPECIFICATION.md and PROJECT_STATUS.md before changing behavior.
- Keep the standalone JUCE application and CMake build portable. Pin JUCE.
- Keep the core buildable without JUCE or hardware and run tests using synthetic audio.
- Keep sampler state under one thread owner. Preallocate buffers before processing and keep blocking work, I/O and UI calls off the audio callback.
- Keep 33,000 Hz signed 12-bit stereo and four banks as core invariants.
- Use shared engine commands for GUI and MIDI integration. Verify Launchpad messages against Novation's Programmer's Reference Guide.
- Report verification by platform and separate offline tests from physical-device tests.
- Update the changelog and project status for each delivered revision. Package full source archives with neither generated output nor downloaded dependencies.

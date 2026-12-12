#include <juce_audio_utils/juce_audio_utils.h>
#include "MidiPorts.h"
#include "RackLookAndFeel.h"

namespace
{
using sampler::Command;
using sampler::CommandKind;

class DeviceCallback final : public juce::AudioIODeviceCallback
{
public:
    sampler::AudioSession session;

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override
    {
        session.start(device->getCurrentSampleRate());
    }

    void audioDeviceStopped() override { session.stop(); }

    void audioDeviceIOCallbackWithContext(const float* const* input, int inputs,
                                          float* const* output, int outputs, int frames,
                                          const juce::AudioIODeviceCallbackContext&) override
    {
        session.process(inputs > 0 ? input[0] : nullptr, inputs > 1 ? input[1] : nullptr,
                        outputs > 0 ? output[0] : nullptr, outputs > 1 ? output[1] : nullptr,
                        frames);
        for (int channel = 2; channel < outputs; ++channel)
            if (output[channel] != nullptr)
                juce::FloatVectorOperations::clear(output[channel], frames);
    }
};

class StereoMeter final : public juce::Component
{
public:
    explicit StereoMeter(juce::String label) : name(std::move(label)) { setTitle(name); }

    void update(sampler::Frame newLevel)
    {
        if (level.left != newLevel.left || level.right != newLevel.right)
        {
            level = newLevel;
            repaint();
        }
    }

    void paint(juce::Graphics& graphics) override
    {
        auto area = getLocalBounds().withSizeKeepingCentre(getWidth(), 48).reduced(4);
        graphics.setColour(rack::muted);
        graphics.setFont(rack::labelFont());
        graphics.drawText(name, area.removeFromTop(17), juce::Justification::centredLeft);
        drawChannel(graphics, area.removeFromTop(14), "L", level.left);
        drawChannel(graphics, area.removeFromTop(14), "R", level.right);
    }

private:
    static void drawChannel(juce::Graphics& graphics, juce::Rectangle<int> area,
                            const juce::String& channel, float gain)
    {
        graphics.setColour(rack::ink);
        graphics.setFont(juce::FontOptions(11.0f));
        graphics.drawText(channel, area.removeFromLeft(15), juce::Justification::centredLeft);
        const auto decibels = juce::Decibels::gainToDecibels(gain, -60.0f);
        const auto text = decibels <= -60.0f ? juce::String("-inf")
                                            : juce::String(decibels, 1);
        graphics.drawText(text, area.removeFromRight(38), juce::Justification::centredRight);
        const auto track = area.reduced(2, 3).toFloat();
        constexpr int segments = 20;
        const auto cell = track.getWidth() / segments;
        const auto lit = juce::roundToInt((decibels + 60.0f) * segments / 60.0f);
        for (int index = 0; index < segments; ++index)
        {
            const auto colour = index >= 19 ? rack::red : index >= 17 ? rack::amber : rack::green;
            graphics.setColour(index < lit ? colour : juce::Colour(0xff30352d));
            graphics.fillRoundedRectangle({track.getX() + index * cell, track.getY(),
                                           cell - 1.5f, track.getHeight()}, 1.0f);
        }
    }

    juce::String name;
    sampler::Frame level{};
};

class TransportProgress final : public juce::Component
{
public:
    void update(double position, juce::String text, juce::Colour colour)
    {
        if (position == progress && text == message && colour == accent)
            return;
        progress = position;
        accent = colour;
        message = std::move(text);
        setTitle(message);
        repaint();
    }

    void paint(juce::Graphics& graphics) override
    {
        const auto track = getLocalBounds().toFloat();
        graphics.setColour(juce::Colour(0xff262a23));
        graphics.fillRoundedRectangle(track, 3.0f);
        graphics.setColour(accent.withAlpha(0.26f));
        graphics.fillRoundedRectangle(track.withWidth(track.getWidth() * static_cast<float>(progress)), 3.0f);
        graphics.setColour(accent);
        graphics.setFont(rack::labelFont());
        graphics.drawFittedText(message, getLocalBounds().reduced(8, 0), juce::Justification::centredLeft, 1);
    }

private:
    double progress{};
    juce::String message;
    juce::Colour accent{rack::amber};
};

class SamplerPanel final : public juce::Component, private juce::Timer,
                           private juce::ChangeListener
{
public:
    SamplerPanel()
    {
        setLookAndFeel(&skin);
        setOpaque(true);
        auto saved = juce::XmlDocument::parse(settingsFile);
        if (saved != nullptr && !saved->hasTagName("DEVICESETUP"))
            saved.reset();

        startupError = devices.initialise(2, 2, saved.get(), true);
        lastSavedSetup = devices.createStateXml();
        devices.addAudioCallback(&callback);
        devices.addChangeListener(this);

        for (std::size_t i = 0; i < banks.size(); ++i)
            bind(banks[i], {}, {CommandKind::bank, static_cast<float>(i)});
        for (std::size_t i = 0; i < memory.size(); ++i)
        {
            auto& button = memory[i];
            button.setButtonText(juce::String(static_cast<int>(durations[i])) + " seconds");
            button.onClick = [this, i] { requestMemory(durations[i]); };
            addAndMakeVisible(button);
        }
        bind(modes[0], "Write", {CommandKind::mode, static_cast<float>(sampler::Mode::write)});
        bind(modes[1], "Play", {CommandKind::mode, static_cast<float>(sampler::Mode::play)});
        bind(triggers[0], "Rpt-Trg", {CommandKind::trigger, static_cast<float>(sampler::Trigger::repeatTrigger)});
        bind(triggers[1], "Trg", {CommandKind::trigger, static_cast<float>(sampler::Trigger::trigger)});
        bind(triggers[2], "Rpt", {CommandKind::trigger, static_cast<float>(sampler::Trigger::repeat)});
        bind(transport, "Transport", {CommandKind::transport});
        transport.setTriggeredOnMouseDown(true);
        configureFader(speed, speedLabel, "Speed + pitch", 50.0, "%", CommandKind::speed);
        configureFader(volume, volumeLabel, "Playback volume", 0.0, "%", CommandKind::volume);

        audioSettings.onClick = [this] { openAudioSettings(); };
        addAndMakeVisible(audioSettings);
        status.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(status);
        addAndMakeVisible(inputMeter);
        addAndMakeVisible(outputMeter);
        addAndMakeVisible(progressBar);
        addAndMakeVisible(midiInput);
        addAndMakeVisible(midiOutput);
        midiInput.setName("MIDI input");
        midiOutput.setName("MIDI output");
        midiInput.onChange = [this] { midi.selectInput(midiInput.getSelectedId() - 2); };
        midiOutput.onChange = [this] { midi.selectOutput(midiOutput.getSelectedId() - 2); };
        addAndMakeVisible(bridgeInput);
        addAndMakeVisible(bridgeOutput);
        bridgeInput.setName("TapeDAW LED feedback input");
        bridgeOutput.setName("TapeDAW controls output");
        bridgeInput.onChange = [this] { midi.selectBridgeInput(bridgeInput.getSelectedId() - 2); };
        bridgeOutput.onChange = [this] { midi.selectBridgeOutput(bridgeOutput.getSelectedId() - 2); };
        addAndMakeVisible(launchpad);
        launchpad.setToggleState(midi.usesLaunchpad(), juce::dontSendNotification);
        launchpad.onClick = [this] { midi.enableLaunchpad(launchpad.getToggleState()); };
        addAndMakeVisible(restoreLive);
        restoreLive.setToggleState(midi.restoresLive(), juce::dontSendNotification);
        restoreLive.onClick = [this] { midi.restoreLiveOnClose(restoreLive.getToggleState()); };
        addAndMakeVisible(midiStatus);
        addAndMakeVisible(memoryStatus);
        addAndMakeVisible(confirmMemoryButton);
        addAndMakeVisible(cancelMemoryButton);
        confirmMemoryButton.onClick = [this] { confirmMemory(); };
        cancelMemoryButton.onClick = [this] { pendingMemory.reset(); };
        midi.scan();
        refreshMidiChoices();
        modes[0].setColour(rack::accentId, rack::red);
        modes[1].setColour(rack::accentId, rack::green);
        for (auto& trigger : triggers)
            trigger.setColour(rack::accentId, rack::violet);
        speed.setColour(juce::Slider::trackColourId, rack::blue);
        volume.setColour(juce::Slider::trackColourId, rack::green);
        capacityReadout.setTitle("Available recording time");
        capacityReadout.setFont(juce::FontOptions(31.0f, juce::Font::bold));
        capacityReadout.setColour(juce::Label::textColourId, rack::amber);
        status.setMinimumHorizontalScale(0.8f);
        addAndMakeVisible(capacityReadout);
        setSize(900, 587);
        refresh();
        startTimerHz(250);
    }

    ~SamplerPanel() override
    {
        stopTimer();
        delete settingsWindow.getComponent();
        devices.removeChangeListener(this);
        saveAudioSetup();
        devices.removeAudioCallback(&callback);
        setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff333638), 0, 0,
                                              juce::Colour(0xff202325), 0,
                                              static_cast<float>(getHeight()), false));
        g.fillAll();

        const auto header = headerBounds.toFloat();
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff404446), header.getTopLeft(),
                                               juce::Colour(0xff2b2f31), header.getBottomLeft(), false));
        g.fillRoundedRectangle(header, 6.0f);
        g.setColour(rack::edge);
        g.drawRoundedRectangle(header.reduced(0.5f), 6.0f, 1.0f);
        drawScrew(g, header.getX() + 12.0f, header.getCentreY());
        drawScrew(g, header.getRight() - 12.0f, header.getCentreY());

        auto title = headerBounds.reduced(28, 8);
        g.setColour(rack::ink);
        g.setFont(rack::labelFont(23.0f));
        g.drawText("PERFORMANCE SAMPLER", title.removeFromTop(28), juce::Justification::centredLeft);
        g.setColour(rack::muted);
        g.setFont(rack::labelFont(11.0f));
        g.drawText("33 kHz  /  12-BIT STEREO", title, juce::Justification::centredLeft);

        drawWell(g, performanceBounds, rack::panel);
        drawWell(g, displayBounds, juce::Colour(0xff1c2019));
        drawWell(g, faderBounds, rack::panel);
        drawWell(g, setupBounds, rack::panel);
        drawHeading(g, bankHeading, "SAMPLE BANKS");
        drawHeading(g, modeHeading, "MODE");
        drawHeading(g, triggerHeading, "TRIGGER");
        drawHeading(g, memoryHeading, "RECORD MEMORY");
        drawHeading(g, capacityHeading, "AVAILABLE RECORDING TIME", rack::amber);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(14);
        headerBounds = area.removeFromTop(60);
        auto header = headerBounds;
        audioSettings.setBounds(header.removeFromRight(175).reduced(26, 13));
        area.removeFromTop(10);

        setupBounds = area.removeFromBottom(110);
        area.removeFromBottom(10);
        faderBounds = area.removeFromBottom(67);
        area.removeFromBottom(10);

        displayBounds = area.removeFromRight(juce::jmax(274, area.getWidth() * 36 / 100));
        area.removeFromRight(10);
        performanceBounds = area;

        auto performance = performanceBounds.reduced(11, 8);
        const auto extra = juce::jmax(0, performance.getHeight() - 276);
        bankHeading = performance.removeFromTop(18);
        layoutRow(banks, performance.removeFromTop(72 + extra / 2));
        auto controls = performance.removeFromTop(56);
        auto mode = controls.removeFromLeft(controls.getWidth() * 2 / 5);
        modeHeading = mode.removeFromTop(16);
        layoutRow(modes, mode);
        triggerHeading = controls.removeFromTop(16);
        layoutRow(triggers, controls);
        transport.setBounds(performance.removeFromTop(60 + extra / 2).reduced(3));
        memoryHeading = performance.removeFromTop(17);
        layoutRow(memory, performance.removeFromTop(37));

        auto display = displayBounds.reduced(15, 11);
        capacityHeading = display.removeFromTop(19);
        capacityReadout.setBounds(display.removeFromTop(40));
        status.setBounds(display.removeFromTop(41));
        const auto meterHeight = 48 + extra / 2;
        inputMeter.setBounds(display.removeFromTop(meterHeight));
        outputMeter.setBounds(display.removeFromTop(meterHeight));
        progressBar.setBounds(display.removeFromTop(26).reduced(0, 2));
        auto confirmation = display.removeFromTop(56);
        memoryStatus.setBounds(confirmation.removeFromTop(22));
        cancelMemoryButton.setBounds(confirmation.removeFromRight(68).reduced(2));
        confirmMemoryButton.setBounds(confirmation.removeFromRight(135).reduced(2));

        auto faders = faderBounds.reduced(11, 7);
        auto speedColumn = faders.removeFromLeft(faders.getWidth() / 2).reduced(7, 0);
        auto volumeColumn = faders.reduced(7, 0);
        speedLabel.setBounds(speedColumn.removeFromTop(17));
        speed.setBounds(speedColumn);
        volumeLabel.setBounds(volumeColumn.removeFromTop(17));
        volume.setBounds(volumeColumn);

        auto setup = setupBounds.reduced(10, 8);
        auto midiRow = setup.removeFromTop(32);
        midiInput.setBounds(midiRow.removeFromLeft(midiRow.getWidth() / 2).reduced(3));
        midiOutput.setBounds(midiRow.reduced(3));
        auto bridgeRow = setup.removeFromTop(32);
        bridgeOutput.setBounds(bridgeRow.removeFromLeft(bridgeRow.getWidth() / 2).reduced(3));
        bridgeInput.setBounds(bridgeRow.reduced(3));
        launchpad.setBounds(setup.removeFromLeft(127));
        restoreLive.setBounds(setup.removeFromLeft(160));
        midiStatus.setBounds(setup);
    }

private:
    static void drawHeading(juce::Graphics& g, juce::Rectangle<int> bounds,
                            juce::String text, juce::Colour colour = rack::muted)
    {
        g.setFont(rack::labelFont());
        g.setColour(colour);
        g.drawText(text, bounds.withTrimmedLeft(3), juce::Justification::centredLeft);
    }

    static void drawScrew(juce::Graphics& g, float x, float y)
    {
        g.setColour(juce::Colour(0xff1c2021));
        g.fillEllipse(x - 4.0f, y - 4.0f, 8.0f, 8.0f);
        g.setColour(juce::Colour(0xff878b87));
        g.drawLine(x - 2.0f, y + 2.0f, x + 2.0f, y - 2.0f, 1.0f);
    }

    static void drawWell(juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour fill)
    {
        const auto well = bounds.toFloat();
        g.setColour(fill);
        g.fillRoundedRectangle(well, 6.0f);
        g.setColour(rack::edge);
        g.drawRoundedRectangle(well.reduced(0.5f), 6.0f, 1.0f);
    }

    template <std::size_t Count>
    static void layoutRow(std::array<juce::TextButton, Count>& buttons, juce::Rectangle<int> row)
    {
        const auto width = row.getWidth() / static_cast<int>(Count);
        for (auto& button : buttons)
            button.setBounds(row.removeFromLeft(width).reduced(3));
    }

    void bind(juce::TextButton& button, juce::String label, Command command)
    {
        button.setButtonText(label);
        button.onClick = [this, command] { send(command); };
        addAndMakeVisible(button);
    }

    void configureFader(juce::Slider& fader, juce::Label& label, juce::String name,
                        double minimum, juce::String suffix, CommandKind kind)
    {
        label.setText(name.toUpperCase(), juce::dontSendNotification);
        label.setFont(rack::labelFont());
        fader.setName(name);
        fader.setSliderStyle(juce::Slider::LinearHorizontal);
        fader.setTextBoxStyle(juce::Slider::TextBoxRight, false, 71, 23);
        fader.setRange(minimum, 100.0, 0.1);
        fader.setValue(100.0, juce::dontSendNotification);
        fader.setTextValueSuffix(suffix);
        fader.onValueChange = [this, &fader, kind] {
            send({kind, static_cast<float>(fader.getValue() / 100.0)});
        };
        addAndMakeVisible(label);
        addAndMakeVisible(fader);
    }

    void send(Command command)
    {
        commandRejected = !callback.session.submit(command);
    }

    void requestMemory(sampler::Memory duration)
    {
        const auto snapshot = callback.session.status();
        if (!snapshot.running || snapshot.transport != sampler::State::idle
            || snapshot.memory == duration)
        {
            pendingMemory.reset();
            return;
        }

        const auto seconds = static_cast<float>(duration);
        if (snapshot.occupied == 0)
        {
            pendingMemory.reset();
            send({CommandKind::memory, seconds});
            return;
        }

        pendingMemory = duration;
    }

    void confirmMemory()
    {
        if (pendingMemory)
        {
            send({CommandKind::confirmedMemory, static_cast<float>(*pendingMemory)});
            pendingMemory.reset();
        }
    }

    void refreshMidiChoices()
    {
        const auto fill = [](juce::ComboBox& box, const juce::Array<juce::MidiDeviceInfo>& devices,
                             int selection, const juce::String& label) {
            box.clear(juce::dontSendNotification);
            box.addItem(label + " off", 1);
            for (int i = 0; i < devices.size(); ++i)
                box.addItem(label + " | " + devices[i].name, i + 2);
            box.setSelectedId(selection + 2, juce::dontSendNotification);
        };
        fill(midiInput, midi.inputChoices(), midi.inputChoice(), "MIDI in");
        fill(midiOutput, midi.outputChoices(), midi.outputChoice(), "MIDI out");
        fill(bridgeOutput, midi.outputChoices(), midi.bridgeOutputChoice(), "TapeDAW controls out");
        fill(bridgeInput, midi.inputChoices(), midi.bridgeInputChoice(), "TapeDAW LEDs in");
    }

    void openAudioSettings()
    {
        if (settingsWindow != nullptr)
        {
            settingsWindow->toFront(true);
            return;
        }

        // Opening device settings stops the current take or playback if the
        // user changes the device. Apply commands on the callback as usual.
        juce::DialogWindow::LaunchOptions options;
        options.dialogTitle = "Audio settings";
        options.dialogBackgroundColour = juce::Colour(0xff242729);
        options.componentToCentreAround = this;
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = true;
        options.resizable = false;
        auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
            devices, 0, 2, 0, 2, false, false, true, false);
        selector->setSize(510, 480);
        options.content.setOwned(selector.release());
        settingsWindow = options.launchAsync();
    }

    void saveAudioSetup()
    {
        auto setup = devices.createStateXml();
        if (devices.getCurrentAudioDevice() == nullptr || setup == nullptr
            || (lastSavedSetup != nullptr && setup->isEquivalentTo(lastSavedSetup.get(), true)))
            return;

        const auto directory = settingsFile.getParentDirectory().createDirectory();
        settingsSaveFailed = directory.failed() || !setup->writeTo(settingsFile);
        if (!settingsSaveFailed)
            lastSavedSetup = std::move(setup);
    }

    void changeListenerCallback(juce::ChangeBroadcaster*) override { saveAudioSetup(); }
    void timerCallback() override
    {
        using sampler::midi::Action;
        for (int events = 0; events < 32; ++events)
        {
            const auto event = midi.nextEvent();
            if (!event)
                break;
            switch (event->action)
            {
                case Action::command: send(event->command); break;
                case Action::requestMemory:
                    requestMemory(static_cast<sampler::Memory>(static_cast<int>(event->command.value)));
                    break;
                case Action::confirm: confirmMemory(); break;
                case Action::cancel: pendingMemory.reset(); break;
            }
        }

        if (midi.takeOverflow())
            midiOverflow = true;
        if (++midiTicks % 8 == 0)
            refresh();
        if (midiTicks >= 250)
        {
            midiTicks = 0;
            if (midi.scan())
                refreshMidiChoices();
        }
    }

    void refresh()
    {
        const auto snapshot = callback.session.status();
        if (!snapshot.running || snapshot.transport != sampler::State::idle)
            pendingMemory.reset();
        midi.updateLights(snapshot, pendingMemory.has_value(), commandRejected || midiOverflow
                          || snapshot.issue != sampler::AudioIssue::none);
        if (midiOverflow)
        {
            midiStatus.setText("MIDI input queue full", juce::dontSendNotification);
            midiOverflow = false;
        }
        else
            midiStatus.setText(midi.statusText(), juce::dontSendNotification);
        confirmMemoryButton.setVisible(pendingMemory.has_value());
        cancelMemoryButton.setVisible(pendingMemory.has_value());
        memoryStatus.setText(pendingMemory ? "Clear banks and switch to "
            + juce::String(static_cast<int>(*pendingMemory)) + " seconds?" : juce::String{},
            juce::dontSendNotification);
        const auto levels = callback.session.levels();
        inputMeter.update(levels.input);
        outputMeter.update(levels.output);
        const auto recording = snapshot.transport == sampler::State::recording;
        const bool playing = snapshot.transport == sampler::State::playing;
        const auto bankLengths = callback.session.bankMilliseconds();
        std::size_t count = 0;
        for (std::size_t i = 0; i < banks.size(); ++i)
        {
            const auto bit = 1U << i;
            const auto selected = (snapshot.selection & bit) != 0;
            count += selected;
            const auto name = juce::String::charToString(static_cast<juce::juce_wchar>('A' + i));
            const auto bankRecording = recording && selected;
            const auto bankPlaying = playing && snapshot.playingBank == i;
            const auto subtitle = bankRecording ? juce::String("RECORDING")
                : (snapshot.occupied & bit) != 0 ? juce::String(bankLengths[i] / 1000.0, 2) + " s"
                : juce::String("EMPTY");
            banks[i].setButtonText(name + "\n" + subtitle);
            const auto activity = bankRecording ? rack::red : bankPlaying ? rack::green
                                                                         : juce::Colours::transparentBlack;
            if (banks[i].findColour(rack::activityColourId) != activity)
            {
                banks[i].setColour(rack::activityColourId, activity);
                banks[i].repaint();
            }
            banks[i].setToggleState(selected, juce::dontSendNotification);
            banks[i].setEnabled(snapshot.running && !recording);
        }
        for (std::size_t i = 0; i < memory.size(); ++i)
        {
            memory[i].setToggleState(snapshot.memory == durations[i], juce::dontSendNotification);
            memory[i].setEnabled(snapshot.running && snapshot.transport == sampler::State::idle);
        }
        for (std::size_t i = 0; i < modes.size(); ++i)
        {
            modes[i].setToggleState(static_cast<std::size_t>(snapshot.mode) == i, juce::dontSendNotification);
            modes[i].setEnabled(snapshot.running);
        }
        for (std::size_t i = 0; i < triggers.size(); ++i)
        {
            triggers[i].setToggleState(static_cast<std::size_t>(snapshot.trigger) == i, juce::dontSendNotification);
            triggers[i].setEnabled(snapshot.running);
        }

        transport.setColour(rack::accentId, recording ? rack::red : playing ? rack::green : rack::amber);
        transport.setButtonText(recording ? "Stop recording" : playing && snapshot.trigger == sampler::Trigger::repeat
                                ? "Stop loop" : "Transport");
        transport.setToggleState(recording || playing, juce::dontSendNotification);
        transport.setEnabled(snapshot.running);
        speed.setEnabled(snapshot.running);
        volume.setEnabled(snapshot.running);
        if (!speed.isMouseButtonDown(true))
            speed.setValue(snapshot.speed * 100.0, juce::dontSendNotification);
        if (!volume.isMouseButtonDown(true))
            volume.setValue(snapshot.volume * 100.0, juce::dontSendNotification);

        const auto seconds = static_cast<double>(count * sampler::Engine::capacityPerBank(snapshot.memory))
                             / sampler::sampleRate;
        juce::String detail = recording ? "Recording" : playing ? "Playing" : "Idle";
        if (playing && snapshot.playingBank < sampler::bankCount)
            detail += " bank " + juce::String::charToString(
                static_cast<juce::juce_wchar>('A' + snapshot.playingBank));
        progressBar.update(snapshot.progress, recording || playing
            ? detail + "  " + juce::String(static_cast<int>(snapshot.progress * 100.0)) + "%"
            : "Transport idle", recording ? rack::red : playing ? rack::green : rack::amber);
        if (!snapshot.running)
            detail = startupError.isEmpty() ? "Open Audio settings to select a device" : startupError;
        else if (snapshot.issue == sampler::AudioIssue::stereoInputRequired)
            detail = "Enable two input channels in Audio settings";
        else if (snapshot.issue == sampler::AudioIssue::stereoOutputRequired)
            detail = "Enable two output channels in Audio settings";
        else if (snapshot.issue == sampler::AudioIssue::unsupportedRate)
            detail = "Recording requires a device rate between 8 and 192 kHz";
        else if (commandRejected)
            detail = "Control unavailable. Try again.";
        else if (settingsSaveFailed)
            detail = "Could not save audio settings";
        else if (devices.getCurrentAudioDevice() != nullptr)
        {
            const auto setup = devices.getAudioDeviceSetup();
            detail = devices.getCurrentAudioDeviceType() + "  |  "
                + juce::String(setup.sampleRate / 1000.0, 1) + " kHz  |  "
                + juce::String(setup.bufferSize) + " samples";
        }
        capacityReadout.setText(juce::String(seconds, 1) + " s", juce::dontSendNotification);
        status.setText(detail, juce::dontSendNotification);
    }

    rack::LookAndFeel skin;
    juce::Rectangle<int> headerBounds, performanceBounds, displayBounds, faderBounds, setupBounds;
    juce::Rectangle<int> bankHeading, modeHeading, triggerHeading, memoryHeading, capacityHeading;
    MidiPorts midi;
    juce::ComboBox midiInput, midiOutput, bridgeInput, bridgeOutput;
    juce::ToggleButton launchpad{"Launchpad X"}, restoreLive{"Restore Live Mode"};
    juce::Label midiStatus, memoryStatus;
    juce::TextButton confirmMemoryButton{"Clear recordings"}, cancelMemoryButton{"Cancel"};
    std::optional<sampler::Memory> pendingMemory;
    unsigned midiTicks{};
    bool midiOverflow{};

    DeviceCallback callback;
    juce::AudioDeviceManager devices;
    juce::Component::SafePointer<juce::DialogWindow> settingsWindow;
    juce::String startupError;
    const juce::File settingsFile = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                        .getChildFile("PerformanceSampler").getChildFile("audio-settings.xml");
    std::unique_ptr<juce::XmlElement> lastSavedSetup;
    bool commandRejected{}, settingsSaveFailed{};
    TransportProgress progressBar;
    StereoMeter inputMeter{"Input (dBFS)"}, outputMeter{"Playback (dBFS)"};

    const std::array<sampler::Memory, 3> durations{
        sampler::Memory::seconds4, sampler::Memory::seconds8, sampler::Memory::seconds12
    };
    std::array<juce::TextButton, sampler::bankCount> banks;
    std::array<juce::TextButton, 3> memory, triggers;
    std::array<juce::TextButton, 2> modes;
    juce::TextButton transport, audioSettings{"Audio settings"};
    juce::Slider speed, volume;
    juce::Label status, capacityReadout, speedLabel, volumeLabel;
};

class SamplerWindow final : public juce::DocumentWindow
{
public:
    SamplerWindow()
        : DocumentWindow("PerformanceSampler", juce::Colour(0xff242729), closeButton)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(new SamplerPanel(), true);
        setResizable(true, false);
        setResizeLimits(810, 587, 1440, 690);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class Application final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "PerformanceSampler"; }
    const juce::String getApplicationVersion() override { return "0.8.0"; }
    void initialise(const juce::String&) override { window = std::make_unique<SamplerWindow>(); }
    void shutdown() override { window.reset(); }

private:
    std::unique_ptr<SamplerWindow> window;
};
}

START_JUCE_APPLICATION(Application)

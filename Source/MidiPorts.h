#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include "MidiMapping.h"

class MidiPorts final : private juce::MidiInputCallback
{
public:
    MidiPorts();
    ~MidiPorts() override;

    bool scan();
    const juce::Array<juce::MidiDeviceInfo>& inputChoices() const noexcept { return inputs; }
    const juce::Array<juce::MidiDeviceInfo>& outputChoices() const noexcept { return outputs; }
    int inputChoice() const;
    int outputChoice() const;
    void selectInput(int choice);
    void selectOutput(int choice);
    int bridgeInputChoice() const;
    int bridgeOutputChoice() const;
    void selectBridgeInput(int choice);
    void selectBridgeOutput(int choice);
    void enableLaunchpad(bool enable);
    void restoreLiveOnClose(bool enable);
    bool usesLaunchpad() const noexcept { return launchpad; }
    bool restoresLive() const noexcept { return restoreLive; }
    juce::String statusText() const;
    bool takeOverflow() noexcept { return overflow.exchange(false); }
    std::optional<sampler::midi::Event> nextEvent() noexcept;
    void updateLights(const sampler::AudioStatus& status, bool confirming, bool error);

private:
    static int choiceFor(const juce::Array<juce::MidiDeviceInfo>& list, const juce::MidiDeviceInfo& wanted);
    class Feedback final : public juce::MidiInputCallback
    {
    public:
        void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage&) override;
        std::array<std::atomic<int>, 100> colours{};
    };

    void connect();
    void connectBridge();
    void updateBridge();
    void closeOutput();
    void sendMode(bool enabled);
    void queryMode();
    void save() const;
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage&) override;

    juce::File settingsFile;
    juce::Array<juce::MidiDeviceInfo> inputs, outputs;
    juce::MidiDeviceInfo wantedInput, wantedOutput, wantedBridgeInput, wantedBridgeOutput;
    Feedback feedback;
    std::unique_ptr<juce::MidiInput> input, bridgeInput;
    std::unique_ptr<juce::MidiOutput> output, bridgeOutput;
    juce::String openedInput, openedOutput, openedBridgeInput, openedBridgeOutput;
    std::atomic<bool> launchpad{false}, overflow{false};
    std::atomic<bool> tapePage{false};
    bool shownTape = false;
    struct BridgeEvent { int type, number; };
    std::array<BridgeEvent, 256> bridgeEvents{};
    juce::AbstractFifo bridgeQueue { static_cast<int>(bridgeEvents.size()) };
    std::array<int, 100> displayedColours{};
    bool restoreLive{true}, fullRefresh{true};
    std::atomic<int> programmerReply{-1};
    sampler::midi::Lights lastLights{};
    sampler::State previousState{sampler::State::idle}, stoppedState{sampler::State::idle};
    double stoppedAt{};

    static constexpr unsigned capacity = 256;
    std::array<sampler::midi::Event, capacity> events{};
    std::atomic<unsigned> read{}, write{};
};

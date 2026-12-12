#include "MidiPorts.h"

#include <algorithm>

namespace
{
juce::MidiMessage modeMessage(bool enabled)
{
    const std::uint8_t bytes[]{0, 0x20, 0x29, 0x02, 0x0c, 0x0e,
                               static_cast<std::uint8_t>(enabled)};
    return juce::MidiMessage::createSysExMessage(bytes, static_cast<int>(sizeof(bytes)));
}
}

MidiPorts::MidiPorts()
    : settingsFile(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("PerformanceSampler").getChildFile("midi-settings.xml"))
{
    if (auto saved = juce::XmlDocument::parse(settingsFile); saved && saved->hasTagName("MIDI"))
    {
        wantedInput = {saved->getStringAttribute("inputName"), saved->getStringAttribute("inputId")};
        wantedOutput = {saved->getStringAttribute("outputName"), saved->getStringAttribute("outputId")};
        wantedBridgeInput = {saved->getStringAttribute("bridgeInName"), saved->getStringAttribute("bridgeInId")};
        wantedBridgeOutput = {saved->getStringAttribute("bridgeOutName"), saved->getStringAttribute("bridgeOutId")};
        launchpad = saved->getBoolAttribute("launchpad");
        restoreLive = saved->getBoolAttribute("restoreLive", true);
    }
}

MidiPorts::~MidiPorts()
{
    if (input)
        input->stop();
    if (bridgeInput)
        bridgeInput->stop();
    closeOutput();
}

int MidiPorts::choiceFor(const juce::Array<juce::MidiDeviceInfo>& list,
                         const juce::MidiDeviceInfo& wanted)
{
    if (wanted.identifier.isEmpty())
        return -1;
    int byName = -1;
    for (int index = 0; index < list.size(); ++index)
    {
        const auto& device = list.getReference(index);
        if (device.identifier == wanted.identifier && device.name == wanted.name)
            return index;
        if (device.name == wanted.name)
            byName = byName == -1 ? index : -2;
    }
    return byName >= 0 ? byName : -1;
}

int MidiPorts::inputChoice() const { return choiceFor(inputs, wantedInput); }
int MidiPorts::outputChoice() const { return choiceFor(outputs, wantedOutput); }
int MidiPorts::bridgeInputChoice() const { return choiceFor(inputs, wantedBridgeInput); }
int MidiPorts::bridgeOutputChoice() const { return choiceFor(outputs, wantedBridgeOutput); }

bool MidiPorts::scan()
{
    auto newInputs = juce::MidiInput::getAvailableDevices();
    auto newOutputs = juce::MidiOutput::getAvailableDevices();
    const bool changed = newInputs != inputs || newOutputs != outputs;
    inputs = std::move(newInputs);
    outputs = std::move(newOutputs);
    connect();
    return changed;
}

void MidiPorts::selectInput(int choice)
{
    wantedInput = choice >= 0 && choice < inputs.size() ? inputs[choice] : juce::MidiDeviceInfo{};
    connect();
    save();
}

void MidiPorts::selectOutput(int choice)
{
    wantedOutput = choice >= 0 && choice < outputs.size() ? outputs[choice] : juce::MidiDeviceInfo{};
    connect();
    save();
}

void MidiPorts::selectBridgeInput(int choice)
{
    wantedBridgeInput = choice >= 0 && choice < inputs.size() ? inputs[choice] : juce::MidiDeviceInfo{};
    connectBridge();
    save();
}

void MidiPorts::selectBridgeOutput(int choice)
{
    wantedBridgeOutput = choice >= 0 && choice < outputs.size() ? outputs[choice] : juce::MidiDeviceInfo{};
    connectBridge();
    save();
}

void MidiPorts::connectBridge()
{
    const auto in = bridgeInputChoice();
    const auto out = bridgeOutputChoice();
    const auto inId = in >= 0 ? inputs[in].identifier : juce::String{};
    const auto outId = out >= 0 ? outputs[out].identifier : juce::String{};
    const auto newIn = inId != openedInput ? inId : juce::String{};
    const auto newOut = outId != openedOutput ? outId : juce::String{};
    if (newIn != openedBridgeInput)
    {
        if (bridgeInput)
            bridgeInput->stop();
        bridgeInput.reset();
        for (auto& colour : feedback.colours)
            colour.store(0);
        openedBridgeInput.clear();
        if (newIn.isNotEmpty())
            bridgeInput = juce::MidiInput::openDevice(newIn, &feedback);
        if (bridgeInput)
        {
            openedBridgeInput = newIn;
            bridgeInput->start();
        }
        fullRefresh = true;
    }
    if (newOut != openedBridgeOutput)
    {
        bridgeOutput.reset();
        openedBridgeOutput.clear();
        if (newOut.isNotEmpty())
            bridgeOutput = juce::MidiOutput::openDevice(newOut);
        if (bridgeOutput)
            openedBridgeOutput = newOut;
    }
}

void MidiPorts::connect()
{
    const auto in = inputChoice();
    const auto out = outputChoice();
    const auto inputId = in >= 0 ? inputs[in].identifier : juce::String{};
    const auto outputId = out >= 0 ? outputs[out].identifier : juce::String{};
    // Release a port before claiming it for the physical Launchpad.
    if (bridgeInput && inputId == openedBridgeInput)
    {
        bridgeInput->stop();
        bridgeInput.reset();
        openedBridgeInput.clear();
        for (auto& colour : feedback.colours)
            colour.store(0);
    }
    if (bridgeOutput && outputId == openedBridgeOutput)
    {
        bridgeOutput.reset();
        openedBridgeOutput.clear();
    }
    if (inputId != openedInput)
    {
        if (input)
            input->stop();
        input.reset();
        openedInput.clear();
        read.store(write.load(std::memory_order_acquire), std::memory_order_release);
        programmerReply.store(-1);
        tapePage.store(false);
        bridgeQueue.reset();
        if (in >= 0)
            input = juce::MidiInput::openDevice(inputId, this);
        if (input)
        {
            openedInput = inputId;
            input->start();
            queryMode();
        }
    }
    if (outputId != openedOutput)
    {
        closeOutput();
        if (out >= 0)
            output = juce::MidiOutput::openDevice(outputId);
        if (output)
        {
            openedOutput = outputId;
            if (launchpad)
            {
                sendMode(true);
                queryMode();
            }
        }
    }
    connectBridge();
}

void MidiPorts::closeOutput()
{
    if (output && launchpad && restoreLive)
        sendMode(false);
    output.reset();
    openedOutput.clear();
    programmerReply.store(-1);
}

void MidiPorts::enableLaunchpad(bool enable)
{
    if (launchpad != enable)
    {
        tapePage.store(false);
        launchpad = enable;
        sendMode(enable);
        queryMode();
        save();
    }
}

void MidiPorts::restoreLiveOnClose(bool enable)
{
    restoreLive = enable;
    save();
}

void MidiPorts::sendMode(bool enabled)
{
    programmerReply.store(-1);
    if (output)
        output->sendMessageNow(modeMessage(enabled));
    fullRefresh = true;
}

void MidiPorts::queryMode()
{
    if (output && launchpad)
    {
        const std::uint8_t bytes[]{0, 0x20, 0x29, 0x02, 0x0c, 0x0e};
        output->sendMessageNow(juce::MidiMessage::createSysExMessage(bytes, static_cast<int>(sizeof(bytes))));
    }
}

juce::String MidiPorts::statusText() const
{
    if (!input)
        return wantedInput.identifier.isEmpty() ? "MIDI input off" : "MIDI input unavailable";
    if (!launchpad)
        return "MIDI connected";
    if (!output)
        return "Launchpad MIDI input | Output unavailable";
    switch (programmerReply.load())
    {
        case 1:
            return tapePage.load()
                ? (bridgeInput && bridgeOutput ? "Launchpad X | TapeDAW page" : "TapeDAW page | Check bridge ports")
                : "Launchpad X | Sampler page";
        case 0: return "Launchpad X | Live Mode reported";
        default: return "Launchpad X | Programmer Mode requested";
    }
}

void MidiPorts::save() const
{
    juce::XmlElement xml("MIDI");
    xml.setAttribute("inputName", wantedInput.name);
    xml.setAttribute("inputId", wantedInput.identifier);
    xml.setAttribute("outputName", wantedOutput.name);
    xml.setAttribute("outputId", wantedOutput.identifier);
    xml.setAttribute("bridgeInName", wantedBridgeInput.name);
    xml.setAttribute("bridgeInId", wantedBridgeInput.identifier);
    xml.setAttribute("bridgeOutName", wantedBridgeOutput.name);
    xml.setAttribute("bridgeOutId", wantedBridgeOutput.identifier);
    xml.setAttribute("launchpad", usesLaunchpad() ? 1 : 0);
    xml.setAttribute("restoreLive", restoreLive ? 1 : 0);
    if (settingsFile.getParentDirectory().createDirectory().wasOk())
        xml.writeTo(settingsFile);
}

void MidiPorts::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
{
    if (launchpad && message.isSysEx() && message.getSysExDataSize() == 7)
    {
        const auto* data = message.getSysExData();
        const auto& header = sampler::midi::launchpadHeader;
        if (std::equal(header.begin(), header.end(), data) && data[5] == 0x0e && data[6] <= 1)
            programmerReply.store(data[6]);
        return;
    }

    if (message.getRawDataSize() != 3)
        return;
    const auto* data = message.getRawData();
    if (launchpad && (data[0] & 15) == 0)
    {
        const auto type = data[0] & 0xf0;
        if (type == 0xb0 && (data[1] == sampler::midi::samplerPageButton
                             || data[1] == sampler::midi::tapePageButton))
        {
            if (data[2] > 0)
                tapePage.store(data[1] == sampler::midi::tapePageButton);
            return;
        }
        if (tapePage.load())
        {
            if (data[2] > 0 && (type == 0x90 || type == 0xb0))
            {
                const auto writeSlot = bridgeQueue.write(1);
                if (writeSlot.blockSize1)
                    bridgeEvents[static_cast<std::size_t>(writeSlot.startIndex1)] = {type, data[1]};
                else
                    overflow.store(true);
            }
            return;
        }
    }
    else if (launchpad)
        return;
    const auto event = sampler::midi::decode(data[0], data[1], data[2], launchpad);
    if (!event)
        return;
    const auto index = write.load(std::memory_order_relaxed);
    const auto next = (index + 1) % capacity;
    if (next == read.load(std::memory_order_acquire))
    {
        overflow.store(true);
        return;
    }
    events[index] = *event;
    write.store(next, std::memory_order_release);
}

std::optional<sampler::midi::Event> MidiPorts::nextEvent() noexcept
{
    const auto index = read.load(std::memory_order_relaxed);
    if (index == write.load(std::memory_order_acquire))
        return {};
    const auto event = events[index];
    read.store((index + 1) % capacity, std::memory_order_release);
    return event;
}

void MidiPorts::Feedback::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
{
    using namespace sampler::midi;
    if (message.getChannel() != tapeChannel || message.getRawDataSize() != 3)
        return;
    const auto* bytes = message.getRawData();
    const auto address = bytes[1];
    if (address < 11 || address >= colours.size() || address % 10 == 0
        || address == samplerPageButton || address == tapePageButton)
        return;
    const auto kind = bytes[0] & 0xf0;
    const bool edge = address >= 91 || address % 10 == 9;
    if ((edge && kind == 0xb0) || (!edge && kind == 0x90))
        colours[address].store(bytes[2], std::memory_order_relaxed);
}

void MidiPorts::updateBridge()
{
    const auto readSlots = bridgeQueue.read(bridgeQueue.getNumReady());
    const auto forward = [this](int start, int size)
    {
        if (!bridgeOutput || !launchpad)
            return;
        for (int i = 0; i < size; ++i)
        {
            const auto event = bridgeEvents[static_cast<std::size_t>(start + i)];
            const auto channel = sampler::midi::tapeChannel;
            const auto make = [&](juce::uint8 value)
            {
                return event.type == 0xb0 ? juce::MidiMessage::controllerEvent(channel, event.number, value)
                                          : juce::MidiMessage::noteOn(channel, event.number, value);
            };
            bridgeOutput->sendMessageNow(make(127));
            // The buttons are momentary commands. Complete the pulse even if a page changes
            // before the corresponding physical release reaches the bridge.
            bridgeOutput->sendMessageNow(make(0));
        }
    };
    forward(readSlots.startIndex1, readSlots.blockSize1);
    forward(readSlots.startIndex2, readSlots.blockSize2);
}

void MidiPorts::updateLights(const sampler::AudioStatus& status, bool confirming, bool error)
{
    updateBridge();
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (status.transport == sampler::State::idle && previousState != sampler::State::idle)
    {
        stoppedState = previousState;
        stoppedAt = now;
    }
    previousState = status.transport;
    if (!output || !launchpad)
        return;

    const bool tape = tapePage.load();
    fullRefresh = fullRefresh || tape != shownTape;
    shownTape = tape;
    if (tape)
    {
        sampler::midi::Packet packet;
        for (const auto byte : sampler::midi::launchpadHeader)
            packet.data[packet.size++] = byte;
        packet.data[packet.size++] = 0x03;
        for (std::size_t i = 11; i < displayedColours.size(); ++i)
        {
            if (i % 10 == 0)
                continue;
            const int colour = i == sampler::midi::samplerPageButton ? 1
                : i == sampler::midi::tapePageButton ? 37 : feedback.colours[i].load(std::memory_order_relaxed);
            if (fullRefresh || colour != displayedColours[i])
            {
                packet.data[packet.size++] = 0; // Static colour from the Launchpad palette.
                packet.data[packet.size++] = static_cast<std::uint8_t>(i);
                packet.data[packet.size++] = static_cast<std::uint8_t>(colour);
                displayedColours[i] = colour;
            }
        }
        if (packet.size > sampler::midi::launchpadHeader.size() + 1)
            output->sendMessageNow(juce::MidiMessage::createSysExMessage(packet.data.data(),
                                                                       static_cast<int>(packet.size)));
        fullRefresh = false;
        return;
    }

    const auto recentStop = now - stoppedAt < 350.0 ? stoppedState : sampler::State::idle;
    auto lights = sampler::midi::lightsFor(status, confirming, error, recentStop);
    lights[sampler::midi::samplerPageButton] = { 8, 90, 24 };
    lights[sampler::midi::tapePageButton] = { 4, 4, 12 };
    const auto packet = sampler::midi::lightsPacket(lights, fullRefresh ? nullptr : &lastLights);
    if (packet.size > sampler::midi::launchpadHeader.size() + 1)
        output->sendMessageNow(juce::MidiMessage::createSysExMessage(packet.data.data(),
                                                                   static_cast<int>(packet.size)));
    lastLights = lights;
    fullRefresh = false;
}

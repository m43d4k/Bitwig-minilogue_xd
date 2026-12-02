#pragma once

#include "ProgramChanger.h"
#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>
#include <vector>

class MinilogueProcessor final : public juce::AudioProcessor
{
public:
    MinilogueProcessor();

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override;
    void reset() override;
    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;

    void getStateInformation(juce::MemoryBlock& data) override;
    void setStateInformation(const void* data, int size) override;
    minilogue::State currentState() const;
    void edit(minilogue::Action action, int value = 0);

private:
    mutable std::mutex stateMutex;
    minilogue::State state;
    std::vector<minilogue::Command> pendingCommands;

    std::vector<minilogue::Command> blockCommands;
    minilogue::MidiOutput output;
};

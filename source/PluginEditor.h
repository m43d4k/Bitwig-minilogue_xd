#pragma once

#include "PluginProcessor.h"

#include <optional>

class MinilogueEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MinilogueEditor(MinilogueProcessor& processor);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    struct NumberField
    {
        juce::Label label;
        juce::TextEditor editor;
        bool editing = false;
    };

    void timerCallback() override { refresh(); }
    void refresh(bool forceNumberRefresh = false);
    void edit(minilogue::Action action, int value = 0);
    void commitNumber(NumberField& field, minilogue::Action action);

    MinilogueProcessor& processor;
    juce::Label title, delayLabel;
    std::array<juce::TextButton, minilogue::bankCount> bankButtons;
    NumberField program, global;
    juce::TextButton decrease { "-" }, increase { "+" }, send { "SEND" };
    juce::ComboBox delay;
    std::optional<minilogue::State> displayedState;
};

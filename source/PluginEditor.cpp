#include "PluginEditor.h"

#include <utility>

namespace
{
using Action = minilogue::Action;

constexpr std::array bankLabels { "B1", "B2", "B3", "B4", "B5" };
const juce::Colour background { 0xff1a1d22 };
const juce::Colour surface { 0xff30353e };
const juce::Colour text { 0xfff2f2f4 };
const juce::Colour selected { 0xffaad9c2 };
} // namespace

MinilogueEditor::MinilogueEditor(MinilogueProcessor& owner) : AudioProcessorEditor(owner), processor(owner)
{
    const auto setupLabel = [this](juce::Label& label, const char* labelText, float size,
                                   juce::Justification justification)
    {
        label.setText(labelText, juce::dontSendNotification);
        label.setFont(juce::Font(juce::FontOptions(size)));
        label.setColour(juce::Label::textColourId, text);
        label.setBorderSize({});
        label.setJustificationType(justification);
        addAndMakeVisible(label);
    };

    setupLabel(title, "minilogue xd", 17.0f, juce::Justification::centred);
    setupLabel(delayLabel, "Delay", 11.0f, juce::Justification::centredLeft);

    const auto setupButton = [this](juce::TextButton& button)
    {
        button.setColour(juce::TextButton::buttonColourId, surface);
        button.setColour(juce::TextButton::buttonOnColourId, selected);
        button.setColour(juce::TextButton::textColourOffId, text);
        button.setColour(juce::TextButton::textColourOnId, background);
        addAndMakeVisible(button);
    };

    for (std::size_t index = 0; index < bankButtons.size(); ++index)
    {
        auto& button = bankButtons[index];
        button.setButtonText(bankLabels[index]);
        button.onClick = [this, index] { edit(Action::bank, static_cast<int>(index)); };
        setupButton(button);
    }

    setupButton(decrease);
    decrease.setTitle("Previous program");
    decrease.onClick = [this] { edit(Action::decrease); };
    setupButton(increase);
    increase.setTitle("Next program");
    increase.onClick = [this] { edit(Action::increase); };
    setupButton(send);
    send.setTitle("Resend selected program");
    send.onClick = [this] { edit(Action::send); };

    const auto setupNumber = [this, &setupLabel](NumberField& field, const char* label,
                                                 const char* tooltip, Action action, float numberSize)
    {
        setupLabel(field.label, label, 12.0f, juce::Justification::centred);
        auto& editor = field.editor;
        editor.setTitle(label);
        editor.setTooltip(tooltip);
        editor.setJustification(juce::Justification::centred);
        editor.setFont(juce::Font(juce::FontOptions(numberSize)));
        editor.setSelectAllWhenFocused(true);
        editor.setColour(juce::TextEditor::backgroundColourId, surface);
        editor.setColour(juce::TextEditor::textColourId, text);
        editor.setColour(juce::TextEditor::outlineColourId, surface);
        editor.setColour(juce::TextEditor::focusedOutlineColourId, selected);
        editor.onTextChange = [&field] { field.editing = true; };
        editor.onReturnKey = [this, &field, action] { commitNumber(field, action); };
        editor.onFocusLost = [this, &field, action]
        {
            if (isShowing())
                commitNumber(field, action);
            else
            {
                field.editing = false;
                refresh(true);
            }
        };
        editor.onEscapeKey = [this, &field]
        {
            field.editing = false;
            refresh(true);
        };
        addAndMakeVisible(editor);
    };

    setupNumber(program, "Program", "Program within the selected bank (1-100)", Action::program, 16.0f);
    setupNumber(global, "Global", "Program across all banks (1-500)", Action::global, 28.0f);

    delay.setTitle("Bank Select to Program Change delay");
    delay.setColour(juce::ComboBox::backgroundColourId, surface);
    delay.setColour(juce::ComboBox::textColourId, text);
    for (const int milliseconds : minilogue::delayValues)
        delay.addItem(juce::String(milliseconds) + " ms", milliseconds + 1);
    delay.onChange = [this] { edit(Action::delay, delay.getSelectedId() - 1); };
    addAndMakeVisible(delay);

    setSize(216, 274);
    refresh();
    startTimerHz(20);
}

void MinilogueEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(background);
}

void MinilogueEditor::resized()
{
    constexpr int bankGap = 4;
    constexpr int labelHeight = 15;
    auto area = getLocalBounds().reduced(12, 10);
    title.setBounds(area.removeFromTop(22));
    area.removeFromTop(4);
    global.label.setBounds(area.removeFromTop(16));
    global.editor.setBounds(area.removeFromTop(41));
    area.removeFromTop(10);

    auto banks = area.removeFromLeft(52);
    area.removeFromLeft(8);
    const int bankHeight = (banks.getHeight() - (minilogue::bankCount - 1) * bankGap) / minilogue::bankCount;
    for (auto& button : bankButtons)
    {
        button.setBounds(banks.removeFromTop(bankHeight));
        banks.removeFromTop(bankGap);
    }

    increase.setBounds(area.removeFromTop(33));
    area.removeFromTop(5);
    decrease.setBounds(area.removeFromTop(33));

    area.removeFromTop(8);
    auto programRow = area.removeFromTop(labelHeight + 25);
    auto programColumn = programRow.removeFromLeft(programRow.getWidth() - 63);
    program.label.setBounds(programColumn.removeFromTop(labelHeight));
    program.editor.setBounds(programColumn);
    send.setBounds(programRow.withTrimmedLeft(6).withTrimmedTop(labelHeight));

    area.removeFromTop(6);
    delayLabel.setBounds(area.removeFromTop(labelHeight));
    delay.setBounds(area);
}

void MinilogueEditor::refresh(bool forceNumberRefresh)
{
    const auto state = processor.currentState();
    const bool stateChanged = displayedState != state;
    if (!stateChanged && !forceNumberRefresh)
        return;

    if (stateChanged)
    {
        const auto selectedBank = static_cast<std::size_t>(state.bankIndex());
        for (std::size_t index = 0; index < bankButtons.size(); ++index)
            bankButtons[index].setToggleState(index == selectedBank, juce::dontSendNotification);

        delay.setSelectedId(state.delayMs + 1, juce::dontSendNotification);
        displayedState = state;
    }

    const auto showNumber = [](NumberField& field, int number)
    {
        const juce::String value(number);
        if (!field.editing && field.editor.getText() != value)
            field.editor.setText(value, false);
    };
    showNumber(program, state.program());
    showNumber(global, state.globalProgram);
}

void MinilogueEditor::edit(Action action, int value)
{
    processor.edit(action, value);
    refresh();
}

void MinilogueEditor::commitNumber(NumberField& field, Action action)
{
    if (!std::exchange(field.editing, false))
        return;

    if (const auto value = minilogue::parseNumber(field.editor.getText().trim().toStdString()))
        processor.edit(action, *value);
    refresh(true);
}

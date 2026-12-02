#include "PluginProcessor.h"
#include "PluginEditor.h"

MinilogueProcessor::MinilogueProcessor() : AudioProcessor(BusesProperties())
{
    pendingCommands.reserve(16);
    blockCommands.reserve(16);
}

void MinilogueProcessor::prepareToPlay(double sampleRate, int)
{
    output.prepare(sampleRate);
}

void MinilogueProcessor::releaseResources()
{
    reset();
}

void MinilogueProcessor::reset()
{
    output.reset();
}

void MinilogueProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const int blockSamples = audio.getNumSamples();
    if (blockSamples == 0)
        return;

    // UI edits and state restoration can take place on another thread.
    // Swap buffers when ready so the processing thread never waits for them.
    {
        const std::unique_lock lock(stateMutex, std::try_to_lock);
        if (lock.owns_lock())
            pendingCommands.swap(blockCommands);
    }

    output.process(blockCommands, blockSamples, [&](minilogue::MidiMessage message, int offset)
    {
        midi.addEvent(message.bytes.data(), message.size, offset);
    });
    blockCommands.clear();
}

minilogue::State MinilogueProcessor::currentState() const
{
    const std::scoped_lock lock(stateMutex);
    return state;
}

void MinilogueProcessor::edit(minilogue::Action action, int value)
{
    bool changed;
    {
        const std::scoped_lock lock(stateMutex);
        auto next = state;
        pendingCommands.push_back(minilogue::apply(next, action, value));
        changed = state != next;
        state = next;
    }

    if (changed)
        updateHostDisplay(ChangeDetails {}.withNonParameterStateChanged(true));
}

void MinilogueProcessor::getStateInformation(juce::MemoryBlock& data)
{
    const auto saved = minilogue::serialize(currentState());
    data.replaceAll(saved.data(), saved.size());
}

void MinilogueProcessor::setStateInformation(const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return;

    const auto restored = minilogue::deserialize({
        static_cast<const unsigned char*>(data), static_cast<std::size_t>(size)
    });
    if (!restored)
        return;

    const std::scoped_lock lock(stateMutex);
    pendingCommands.clear();
    pendingCommands.push_back({ minilogue::Send::restore, *restored });
    state = *restored;
}

juce::AudioProcessorEditor* MinilogueProcessor::createEditor()
{
    return new MinilogueEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MinilogueProcessor;
}

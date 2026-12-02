#include "ProgramChanger.h"

#include <charconv>
#include <limits>

namespace minilogue
{
namespace
{
constexpr auto stateMagic = std::to_array<unsigned char>({ 'M', 'X', 'D', 0 });
constexpr unsigned char stateVersion = 1;

bool validDelay(int value)
{
    return std::find(delayValues.begin(), delayValues.end(), value) != delayValues.end();
}
} // namespace

std::optional<int> parseNumber(std::string_view text)
{
    if (text.starts_with('+'))
    {
        text.remove_prefix(1);
        if (text.starts_with('-'))
            return std::nullopt;
    }

    if (text.empty())
        return std::nullopt;

    int value = 0;
    const auto* end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    if (parsed.ptr != end)
        return std::nullopt;
    if (parsed.ec == std::errc::result_out_of_range)
        return text.starts_with('-') ? std::numeric_limits<int>::min() : std::numeric_limits<int>::max();
    return value;
}

Command apply(State& state, Action action, int value)
{
    switch (action)
    {
        case Action::bank:
            state.globalProgram = std::clamp(value, 0, bankCount - 1) * programCount + 1;
            break;
        case Action::program:
            state.globalProgram = state.bankIndex() * programCount + std::clamp(value, 1, programCount);
            break;
        case Action::global:
            state.globalProgram = std::clamp(value, 1, globalProgramCount);
            break;
        case Action::increase:
            state.globalProgram = state.globalProgram == globalProgramCount ? 1 : state.globalProgram + 1;
            break;
        case Action::decrease:
            state.globalProgram = state.globalProgram == 1 ? globalProgramCount : state.globalProgram - 1;
            break;
        case Action::send:
            break;
        case Action::delay:
            if (validDelay(value))
                state.delayMs = value;
            return { Send::delay, state };
    }

    return { Send::selection, state };
}

SavedState serialize(State state)
{
    const auto global = static_cast<unsigned int>(state.globalProgram);
    return { stateMagic[0], stateMagic[1], stateMagic[2], stateMagic[3], stateVersion,
             static_cast<unsigned char>(global & 0xffu), static_cast<unsigned char>(global >> 8),
             static_cast<unsigned char>(state.delayMs) };
}

std::optional<State> deserialize(std::span<const unsigned char> bytes)
{
    if (bytes.size() != SavedState {}.size() || !std::equal(stateMagic.begin(), stateMagic.end(), bytes.begin())
        || bytes[4] != stateVersion)
        return std::nullopt;

    const State state { bytes[5] | (bytes[6] << 8), bytes[7] };
    if (state.globalProgram < 1 || state.globalProgram > globalProgramCount || !validDelay(state.delayMs))
        return std::nullopt;

    return state;
}
} // namespace minilogue

#include "ProgramChanger.h"

#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string_view>
#include <vector>

using namespace minilogue;

namespace
{
struct Output
{
    MidiMessage message;
    int offset;
    bool operator==(const Output&) const = default;
};

void check(bool passed, std::string_view name)
{
    if (!passed)
    {
        std::cerr << "Failed: " << name << '\n';
        std::exit(EXIT_FAILURE);
    }
}

struct Fixture
{
    std::vector<Output> process(int samples, std::initializer_list<Command> commands = {})
    {
        std::vector<Output> result;
        sender.process(commands, samples, [&](MidiMessage message, int offset)
        {
            result.push_back({ message, offset });
        });
        return result;
    }

    MidiOutput sender { 48000 };
};

constexpr MidiMessage cc(int value)
{
    return {{ 0xb0, 32, static_cast<unsigned char>(value) }, 3};
}

constexpr MidiMessage pc(int value)
{
    return {{ 0xc0, static_cast<unsigned char>(value), 0 }, 2};
}

void programSelection()
{
    constexpr int expectedBanks = 5;
    constexpr int expectedPrograms = 100;
    check(bankCount == expectedBanks && programCount == expectedPrograms,
          "minilogue xd has 5 banks of 100 programs");

    State state;
    Fixture fixture;
    check(state == State { 1, 0 }, "default is Global 1 with 0 ms delay");
    check(fixture.process(128).empty(), "new instance is silent");

    for (int bank = 0; bank < expectedBanks; ++bank)
    {
        for (int program = 1; program <= expectedPrograms; ++program)
        {
            const int global = bank * expectedPrograms + program;
            const auto selection = apply(state, Action::global, global);
            check(state.globalProgram == global && state.bankIndex() == bank && state.program() == program,
                  "Global maps to Bank and Program");
            check(fixture.process(128, { selection }) == std::vector<Output> {
                { cc(bank), 0 }, { pc(program - 1), 0 }
            }, "each selection sends its CC#32 before Program Change");
        }

        const auto selection = apply(state, Action::bank, bank);
        check(state.bankIndex() == bank && state.program() == 1, "bank selection resets Program");
        check(fixture.process(128, { selection }) == std::vector<Output> {
            { cc(bank), 0 }, { pc(0), 0 }
        }, "bank selection sends the first program");

        apply(state, Action::program, -10);
        check(state.bankIndex() == bank && state.program() == 1, "Program clamps at 1");
        const auto highProgram = apply(state, Action::program, 110);
        check(state.bankIndex() == bank && state.program() == 100, "Program clamps at 100");
        check(fixture.process(128, { highProgram }) == std::vector<Output> {
            { cc(bank), 0 }, { pc(99), 0 }
        }, "Program 100 sends PC 99");

        const int nextBank = (bank + 1) % expectedBanks;
        const auto next = apply(state, Action::increase);
        check(state.bankIndex() == nextBank && state.program() == 1, "advance across bank boundary");
        check(fixture.process(128, { next }) == std::vector<Output> {
            { cc(nextBank), 0 }, { pc(0), 0 }
        }, "advance sends next bank, Program 1");

        const auto previous = apply(state, Action::decrease);
        check(state.bankIndex() == bank && state.program() == 100, "go back across bank boundary");
        check(fixture.process(128, { previous }) == std::vector<Output> {
            { cc(bank), 0 }, { pc(99), 0 }
        }, "go back sends previous bank, Program 100");
    }

    apply(state, Action::global, -1);
    check(state.globalProgram == 1, "Global clamps at 1");
    apply(state, Action::global, 501);
    check(state.globalProgram == 500, "Global clamps at 500");
    apply(state, Action::global, 242);
    const auto resend = apply(state, Action::send);
    check(state.globalProgram == 242, "SEND preserves the selection");
    check(fixture.process(128, { resend }) == std::vector<Output> {
        { cc(2), 0 }, { pc(41), 0 }
    }, "SEND resends both messages");
}

void numberInput()
{
    check(parseNumber("242") == 242 && parseNumber("+2") == 2 && parseNumber("-9") == -9,
          "number fields accept decimal integers");
    check(!parseNumber("") && !parseNumber("-") && !parseNumber("1.5") && !parseNumber("20x")
              && !parseNumber("+-2"),
          "number fields reject invalid input");
    State state;
    apply(state, Action::global, *parseNumber("99999999999999999999999"));
    check(state.globalProgram == 500, "oversized positive integer clamps at the upper bound");
    apply(state, Action::global, *parseNumber("-99999999999999999999999"));
    check(state.globalProgram == 1, "oversized negative integer clamps at the lower bound");
}

void combinedSelection()
{
    for (const int delay : { 0, 5, 10 })
    {
        Fixture fixture;
        State state { 98, delay };
        const auto first = apply(state, Action::increase);
        const auto second = apply(state, Action::increase);
        const auto last = apply(state, Action::increase);
        const auto resend = apply(state, Action::send);
        check(fixture.process(512, { first, second, last, resend }) == std::vector<Output> {
            { cc(1), 0 }, { pc(0), delay * 48 }
        }, "same-block selection and SEND emit only the final state");
    }

    Fixture fixture;
    State state { 99, 5 };
    fixture.process(128, { apply(state, Action::increase) });
    const auto first = apply(state, Action::increase);
    const auto noDelay = apply(state, Action::delay, 0);
    const auto last = apply(state, Action::increase);
    check(fixture.process(128, { first, noDelay, last }) == std::vector<Output> {
        { cc(1), 0 }, { pc(1), 0 }
    }, "an earlier UI selection cancels an obsolete PC before a Delay change");

    const auto delayed = apply(state, Action::delay, 5);
    const auto intermediate = apply(state, Action::program, 10);
    const auto final = apply(state, Action::global, 304);
    const auto longerDelay = apply(state, Action::delay, 10);
    check(fixture.process(512, { delayed, intermediate, final, longerDelay }) == std::vector<Output> {
        { cc(3), 0 }, { pc(3), 480 }
    }, "a subsequent Delay change reschedules the final Program Change");
}

void delayedOutput()
{
    Fixture fixture;
    State state { 499, 5 };
    check(fixture.process(128, { { Send::selection, state } }) == std::vector<Output> {
        { cc(4), 0 }
    }, "CC is immediate and PC waits across processing blocks");
    check(fixture.process(128) == std::vector<Output> { { pc(98), 112 } }, "5 ms at 48 kHz");

    state.delayMs = 10;
    fixture.process(128, { { Send::selection, state } });
    check(fixture.process(128, { apply(state, Action::bank, 1) }) == std::vector<Output> {
        { cc(1), 0 }
    }, "latest bank sent immediately");
    check(fixture.process(352).empty(), "obsolete PC is dropped and its replacement waits 10 ms");
    check(fixture.process(128) == std::vector<Output> { { pc(0), 0 } }, "replacement at block boundary");

    apply(state, Action::global, 144);
    fixture.process(128, { { Send::selection, state } });
    check(fixture.process(128, { apply(state, Action::delay, 5) }).empty(), "Delay does not resend CC");
    check(fixture.process(128) == std::vector<Output> { { pc(43), 112 } }, "Delay restarts wait");

    fixture.process(128, { { Send::selection, state } });
    check(fixture.process(128, { apply(state, Action::delay, 0) }) == std::vector<Output> {
        { pc(43), 0 }
    }, "0 ms flushes the pending PC only");
    check(fixture.process(128, { apply(state, Action::delay, 10) }).empty(), "Delay alone is silent");

    fixture.process(32, { { Send::selection, state } });
    fixture.sender.reset();
    check(fixture.process(512).empty(), "reset drops the delayed PC");
}

void savedState()
{
    const State saved { 500, 5 };
    const auto bytes = serialize(saved);
    check(deserialize(bytes) == saved, "Global above 255 and Delay survive serialization");
    check(!deserialize(std::span(bytes).first(bytes.size() - 1)), "truncated state is rejected");
    auto invalid = bytes;
    invalid.back() = 2;
    check(!deserialize(invalid), "invalid Delay is rejected");
    check(!deserialize(serialize({ 0, 0 })) && !deserialize(serialize({ 501, 10 })),
          "invalid Global is rejected");

    Fixture fixture;
    fixture.process(128, { { Send::selection, { 99, 5 } } });
    check(fixture.process(512, { { Send::restore, { 344, 10 } } }) == std::vector<Output> {
        { cc(3), 0 }, { pc(43), 480 }
    }, "restore replaces pending PC and uses the saved Delay");
    check(fixture.process(512).empty(), "restore does not repeat");

    State edited { 143, 0 };
    const auto first = apply(edited, Action::increase);
    const auto last = apply(edited, Action::increase);
    check(fixture.process(128, { { Send::restore, { 143, 0 } }, first, last }) == std::vector<Output> {
        { cc(1), 0 }, { pc(42), 0 }, { cc(1), 0 }, { pc(44), 0 }
    }, "restore and same-block UI selections are handled separately");
}
} // namespace

int main()
{
    programSelection();
    numberInput();
    combinedSelection();
    delayedOutput();
    savedState();
}

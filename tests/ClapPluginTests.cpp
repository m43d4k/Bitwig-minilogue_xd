#include "ProgramChanger.h"

#include <clap/clap.h>
#include <dlfcn.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>

namespace
{
void check(bool passed, std::string_view name)
{
    if (!passed)
    {
        std::cerr << "Failed: " << name << '\n';
        std::exit(EXIT_FAILURE);
    }
}

struct MidiEvent
{
    uint32_t time;
    std::array<uint8_t, 3> bytes;
    bool operator==(const MidiEvent&) const = default;
};

clap_event_midi_t midiInput(uint32_t time, std::array<uint8_t, 3> bytes)
{
    return { { sizeof(clap_event_midi_t), time, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0 },
             0, { bytes[0], bytes[1], bytes[2] } };
}

std::vector<MidiEvent> process(const clap_plugin_t* plugin, uint32_t frames,
                               std::span<const clap_event_midi_t> input = {})
{
    clap_input_events_t inputEvents {
        &input,
        [](const clap_input_events_t* list)
        {
            return static_cast<uint32_t>(static_cast<const decltype(input)*>(list->ctx)->size());
        },
        [](const clap_input_events_t* list, uint32_t index)
        {
            return &(*static_cast<const decltype(input)*>(list->ctx))[index].header;
        }
    };

    std::vector<MidiEvent> output;
    output.reserve(16);
    clap_output_events_t outputEvents {
        &output,
        [](const clap_output_events_t* list, const clap_event_header_t* event)
        {
            check(event->space_id == CLAP_CORE_EVENT_SPACE_ID && event->type == CLAP_EVENT_MIDI
                      && event->size == sizeof(clap_event_midi_t), "expected MIDI event");
            const auto& midi = *reinterpret_cast<const clap_event_midi_t*>(event);
            check(midi.port_index == 0, "uses the only output port");
            static_cast<std::vector<MidiEvent>*>(list->ctx)->push_back({
                event->time, { midi.data[0], midi.data[1], midi.data[2] }
            });
            return true;
        }
    };

    clap_event_transport_t transport {};
    transport.header = { sizeof(transport), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_TRANSPORT, 0 };

    clap_process_t block {};
    block.steady_time = -1;
    block.frames_count = frames;
    block.transport = &transport;
    block.in_events = &inputEvents;
    block.out_events = &outputEvents;
    check(plugin->process(plugin, &block) != CLAP_PROCESS_ERROR, "process stopped transport block");
    return output;
}

void loadState(const clap_plugin_t* plugin, const clap_plugin_state_t* state, minilogue::State selection)
{
    const auto bytes = minilogue::serialize(selection);
    std::span<const unsigned char> remaining(bytes);
    clap_istream_t stream {
        &remaining,
        [](const clap_istream_t* input, void* buffer, uint64_t size) -> int64_t
        {
            auto& data = *static_cast<std::span<const unsigned char>*>(input->ctx);
            const auto count = std::min<uint64_t>(data.size(), size);
            if (count == 0)
                return 0;
            std::memcpy(buffer, data.data(), count);
            data = data.subspan(count);
            return static_cast<int64_t>(count);
        }
    };
    check(state->load(plugin, &stream), "CLAP loads saved selection");
}

void checkSavedState(const clap_plugin_t* plugin, const clap_plugin_state_t* state,
                     minilogue::State selection)
{
    std::vector<unsigned char> bytes;
    clap_ostream_t stream {
        &bytes,
        [](const clap_ostream_t* output, const void* buffer, uint64_t size) -> int64_t
        {
            auto& data = *static_cast<std::vector<unsigned char>*>(output->ctx);
            const auto* begin = static_cast<const unsigned char*>(buffer);
            data.insert(data.end(), begin, begin + size);
            return static_cast<int64_t>(size);
        }
    };
    check(state->save(plugin, &stream) && minilogue::deserialize(bytes) == selection,
          "CLAP saves Global and Delay");
}

void checkPorts(const clap_plugin_t* plugin)
{
    const auto* audio = static_cast<const clap_plugin_audio_ports_t*>(plugin->get_extension(plugin, CLAP_EXT_AUDIO_PORTS));
    check(audio && audio->count(plugin, true) == 0 && audio->count(plugin, false) == 0, "no audio ports");

    const auto* notes = static_cast<const clap_plugin_note_ports_t*>(plugin->get_extension(plugin, CLAP_EXT_NOTE_PORTS));
    check(notes, "note ports extension");
    for (const bool isInput : { true, false })
    {
        clap_note_port_info_t info {};
        check(notes->count(plugin, isInput) == 1 && notes->get(plugin, 0, isInput, &info),
              "one note port in each direction");
        check((info.supported_dialects & CLAP_NOTE_DIALECT_MIDI) != 0, "MIDI dialect on both ports");
    }
}

void checkProcessing(const clap_plugin_t* plugin, const clap_plugin_state_t* state)
{
    checkSavedState(plugin, state, { 1, 0 });
    check(plugin->activate(plugin, 48000, 1, 512), "activate CLAP");
    check(plugin->start_processing(plugin), "start CLAP processing");
    check(process(plugin, 128).empty(), "a new instance sends no selection");

    loadState(plugin, state, { 500, 0 });
    const std::array input {
        midiInput(0, { 0x92, 60, 97 }),
        midiInput(0, { 0xb7, 32, 3 }),
        midiInput(0, { 0xc3, 19, 0 }),
        midiInput(40, { 0xe2, 1, 65 }),
        midiInput(97, { 0x82, 60, 40 })
    };
    check(process(plugin, 128, input) == std::vector<MidiEvent> {
        { 0, { 0x92, 60, 97 } }, { 0, { 0xb7, 32, 3 } }, { 0, { 0xc3, 19, 0 } },
        { 0, { 0xb0, 32, 4 } }, { 0, { 0xc0, 99, 0 } },
        { 40, { 0xe2, 1, 65 } }, { 97, { 0x82, 60, 40 } }
    }, "MIDI Thru preserves bytes, timing and order before generated events at the same time");
    checkSavedState(plugin, state, { 500, 0 });

    loadState(plugin, state, { 242, 5 });
    check(process(plugin, 128) == std::vector<MidiEvent> { { 0, { 0xb0, 32, 2 } } },
          "state restore sends CC#32 in the first block");
    const std::array delayedInput { midiInput(112, { 0xb4, 1, 80 }) };
    check(process(plugin, 128, delayedInput) == std::vector<MidiEvent> {
        { 112, { 0xb4, 1, 80 } }, { 112, { 0xc0, 41, 0 } }
    }, "restored Delay spans blocks and Thru precedes the delayed Program Change");
    check(process(plugin, 128).empty(), "restored selection is sent once without an editor");
    checkSavedState(plugin, state, { 242, 5 });

    loadState(plugin, state, { 499, 10 });
    check(process(plugin, 128) == std::vector<MidiEvent> { { 0, { 0xb0, 32, 4 } } },
          "restore starts a delayed selection");
    plugin->reset(plugin);
    check(process(plugin, 512).empty(), "CLAP reset cancels a pending Program Change");

    plugin->stop_processing(plugin);
    plugin->deactivate(plugin);
}
} // namespace

int main(int argc, char** argv)
{
    check(argc == 3, "expected CLAP binary and bundle paths");
    auto* library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!library)
    {
        std::cerr << dlerror() << '\n';
        return EXIT_FAILURE;
    }

    const auto* entry = static_cast<const clap_plugin_entry_t*>(dlsym(library, "clap_entry"));
    check(entry && clap_version_is_compatible(entry->clap_version) && entry->init(argv[2]), "load CLAP entry");
    const auto* factory = static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    check(factory && factory->get_plugin_count(factory) == 1, "one plugin in the factory");
    const auto* descriptor = factory->get_plugin_descriptor(factory, 0);
    check(descriptor && descriptor->features
              && std::string_view(descriptor->id) == "com.m43d4k.bitwig-minilogue-xd"
              && std::string_view(descriptor->name) == "Bitwig-minilogue_xd", "CLAP identity");
    bool noteEffect = false;
    for (auto feature = descriptor->features; *feature; ++feature)
        noteEffect |= std::string_view(*feature) == CLAP_PLUGIN_FEATURE_NOTE_EFFECT;
    check(noteEffect, "CLAP note-effect feature");

    const auto noRequest = [](const clap_host_t*) {};
    const clap_host_t host {
        CLAP_VERSION, nullptr, "CLAP test host", nullptr, nullptr, "1",
        [](const clap_host_t*, const char*) -> const void* { return nullptr; },
        noRequest, noRequest, noRequest
    };
    const auto* plugin = factory->create_plugin(factory, &host, descriptor->id);
    check(plugin && plugin->init(plugin), "initialize plugin without an editor");
    checkPorts(plugin);
    const auto* state = static_cast<const clap_plugin_state_t*>(plugin->get_extension(plugin, CLAP_EXT_STATE));
    check(state, "CLAP state extension");
    checkProcessing(plugin, state);
    plugin->destroy(plugin);
    entry->deinit();
    dlclose(library);
}

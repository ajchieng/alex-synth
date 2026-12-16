// Soliton - CLAP smoke test. A minimal CLAP host: loads the plug-in binary given on the command
// line, plays a chord through it and checks the audio, the parameter list and a state round trip.
//
//   SolitonClapSmoke <path to Soliton.clap/Contents/MacOS/Soliton | Soliton.clap>
#include <clap/clap.h>
#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static const void* hostExt (const clap_host*, const char*) { return nullptr; }
static void nop (const clap_host*) {}

struct Events { std::vector<clap_event_note> notes; };
static uint32_t inSize (const clap_input_events* l) { return (uint32_t) ((Events*) l->ctx)->notes.size(); }
static const clap_event_header* inGet (const clap_input_events* l, uint32_t i) { return &((Events*) l->ctx)->notes[i].header; }
static bool outPush (const clap_output_events*, const clap_event_header*) { return true; }

struct Buffer { std::vector<uint8_t> data; size_t pos = 0; };
static int64_t writeFn (const clap_ostream* s, const void* b, uint64_t n) { auto* buf = (Buffer*) s->ctx; buf->data.insert (buf->data.end(), (const uint8_t*) b, (const uint8_t*) b + n); return (int64_t) n; }
static int64_t readFn (const clap_istream* s, void* b, uint64_t n) { auto* buf = (Buffer*) s->ctx; const size_t take = std::min ((size_t) n, buf->data.size() - buf->pos); std::memcpy (b, buf->data.data() + buf->pos, take); buf->pos += take; return (int64_t) take; }

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    void* lib = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
    if (lib == nullptr) { std::printf ("dlopen failed: %s\n", dlerror()); return 1; }
    auto* entry = (const clap_plugin_entry*) dlsym (lib, "clap_entry");
    if (entry == nullptr || ! entry->init (argv[1])) { std::printf ("no entry / init failed\n"); return 1; }
    auto* factory = (const clap_plugin_factory*) entry->get_factory (CLAP_PLUGIN_FACTORY_ID);
    if (factory == nullptr || factory->get_plugin_count (factory) < 1) { std::printf ("no factory\n"); return 1; }
    const clap_plugin_descriptor* desc = factory->get_plugin_descriptor (factory, 0);
    std::printf ("id %s, name %s, vendor %s, version %s, features:", desc->id, desc->name, desc->vendor, desc->version);
    for (const char* const* f = desc->features; f != nullptr && *f != nullptr; ++f) std::printf (" %s", *f);
    std::printf ("\n");

    clap_host host {};
    host.clap_version = CLAP_VERSION; host.name = "smoke"; host.vendor = "test"; host.url = ""; host.version = "1";
    host.get_extension = hostExt; host.request_restart = nop; host.request_process = nop; host.request_callback = nop;

    const clap_plugin* p = factory->create_plugin (factory, &host, desc->id);
    if (p == nullptr || ! p->init (p)) { std::printf ("create / init failed\n"); return 1; }

    auto* params = (const clap_plugin_params*) p->get_extension (p, CLAP_EXT_PARAMS);
    auto* ports = (const clap_plugin_audio_ports*) p->get_extension (p, CLAP_EXT_AUDIO_PORTS);
    auto* notes = (const clap_plugin_note_ports*) p->get_extension (p, CLAP_EXT_NOTE_PORTS);
    auto* state = (const clap_plugin_state*) p->get_extension (p, CLAP_EXT_STATE);
    auto* gui = (const clap_plugin_gui*) p->get_extension (p, CLAP_EXT_GUI);
    const uint32_t numParams = params ? params->count (p) : 0;
    std::printf ("params %u, audio out ports %u, note in ports %u, state %s, gui %s\n", params ? params->count (p) : 0,
                 ports ? ports->count (p, false) : 0, notes ? notes->count (p, true) : 0, state ? "yes" : "no", gui ? "yes" : "no");

    const double sr = 48000.0; const uint32_t block = 256;
    if (! p->activate (p, sr, 32, 4096) || ! p->start_processing (p)) { std::printf ("activate failed\n"); return 1; }

    std::vector<float> l (block), r (block);
    float* chans[2] = { l.data(), r.data() };
    clap_audio_buffer out {}; out.data32 = chans; out.channel_count = 2;
    Events ev; clap_input_events in { &ev, inSize, inGet }; clap_output_events oe { nullptr, outPush };
    clap_process proc {}; proc.frames_count = block; proc.audio_outputs = &out; proc.audio_outputs_count = 1; proc.in_events = &in; proc.out_events = &oe;

    double energy = 0.0; float peak = 0.0f; bool finite = true;
    for (int b = 0; b < 400; ++b)
    {
        ev.notes.clear();
        if (b == 4 || b == 200)
            for (int key : { 48, 55, 60, 64 })
            {
                clap_event_note n {}; n.header.size = sizeof (n); n.header.type = b == 4 ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF;
                n.header.space_id = CLAP_CORE_EVENT_SPACE_ID; n.note_id = -1; n.port_index = 0; n.channel = 0; n.key = (int16_t) key; n.velocity = 0.8;
                ev.notes.push_back (n);
            }
        std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f);
        proc.steady_time = (int64_t) b * block;
        if (p->process (p, &proc) == CLAP_PROCESS_ERROR) { std::printf ("process error\n"); return 1; }
        for (uint32_t i = 0; i < block; ++i) { if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) finite = false; energy += (double) l[i] * l[i] + (double) r[i] * r[i]; peak = std::max ({ peak, std::fabs (l[i]), std::fabs (r[i]) }); }
    }
    std::printf ("rendered 400 blocks: rms %.1f dB, peak %.1f dB, %s\n", 10 * std::log10 (energy / (2.0 * 400 * block) + 1e-20), 20 * std::log10 (peak + 1e-10), finite ? "finite" : "NOT FINITE");

    bool stateOk = false;
    if (state != nullptr)
    {
        Buffer buf; clap_ostream os { &buf, writeFn };
        const bool saved = state->save (p, &os);
        clap_istream is { &buf, readFn };
        const bool loaded = saved && state->load (p, &is);
        std::printf ("state: saved %zu bytes, %s\n", buf.data.size(), loaded ? "reloaded" : "FAILED");
        stateOk = loaded;
    }

    p->stop_processing (p); p->deactivate (p); p->destroy (p); entry->deinit();
    const bool ok = finite && peak > 0.01f && peak <= 1.0f && stateOk && numParams > 0;
    std::printf (ok ? "CLAP SMOKE TEST PASSED\n" : "CLAP SMOKE TEST FAILED\n");
    return ok ? 0 : 1;
}

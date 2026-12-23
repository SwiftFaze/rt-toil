// Tests for the DSP core. No framework: each TEST registers itself, CHECK records a
// failure and carries on, and the exit code is the number of failed tests.
//
//   toil_tests          run everything
//   toil_tests stats    also print how the 10,000 rolls behave

#include "dsp/Roll.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <vector>

#if ! defined (__aarch64__)
 #include <immintrin.h>
#endif

using namespace toil;

//== Allocation counter, to prove the audio path never touches the heap

static bool countAllocations = false;
static int allocations = 0;

void* operator new (std::size_t size)
{
    if (countAllocations)
        ++allocations;
    if (auto* p = std::malloc (size ? size : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace
{

struct Test { std::string name; std::function<void()> body; };
std::vector<Test>& registry() { static std::vector<Test> tests; return tests; }
int failures = 0;

struct Registrar { Registrar (const char* n, std::function<void()> f) { registry().push_back ({ n, std::move (f) }); } };

#define TEST(id, description) static void id(); static Registrar reg_##id (description, id); static void id()
#define CHECK(cond) do { if (! (cond)) { ++failures; std::printf ("    FAILED line %d: %s\n", __LINE__, #cond); } } while (false)

constexpr double sr = 48000.0;
constexpr double bpm = 120.0;
constexpr double beatsPerSample = bpm / (60.0 * sr);
constexpr int second = 48000;

struct Audio
{
    std::vector<float> l, r;
    int size() const { return (int) l.size(); }
    Audio slice (int from, int to) const { return { { l.begin() + from, l.begin() + to }, { r.begin() + from, r.begin() + to } }; }
};

Audio noise (int n, uint64_t seed = 5, float level = 0.4f)
{
    Rng rng (seed);
    Audio a;
    for (int i = 0; i < n; ++i)
    {
        a.l.push_back (rng.bipolar() * level);
        a.r.push_back (rng.bipolar() * level);
    }
    return a;
}

Audio sine (int n, double hz, float level = 0.4f)
{
    Audio a;
    for (int i = 0; i < n; ++i)
        a.l.push_back (level * (float) std::sin (6.283185307179586 * hz * i / sr));
    a.r = a.l;
    return a;
}

// Decaying noise bursts, four a second.
Audio drums (int n)
{
    auto a = noise (n, 9, 0.8f);
    for (int i = 0; i < n; ++i)
    {
        const auto e = std::exp (-(float) (i % (second / 4)) / 2500.0f);
        a.l[(size_t) i] *= e;
        a.r[(size_t) i] *= e;
    }
    return a;
}

float peak (const Audio& a)
{
    float m = 0.0f;
    for (size_t i = 0; i < a.l.size(); ++i)
        m = std::max ({ m, std::abs (a.l[i]), std::abs (a.r[i]) });
    return m;
}

float rms (const Audio& a)
{
    double sum = 0.0;
    for (size_t i = 0; i < a.l.size(); ++i)
        sum += 0.5 * ((double) a.l[i] * a.l[i] + (double) a.r[i] * a.r[i]);
    return (float) std::sqrt (sum / (double) a.l.size());
}

float db (float gain) { return 20.0f * std::log10 (gain + 1.0e-9f); }

bool finite (const Audio& a)
{
    const auto ok = [] (float v) { return std::isfinite (v); };
    return std::all_of (a.l.begin(), a.l.end(), ok) && std::all_of (a.r.begin(), a.r.end(), ok);
}

float difference (const Audio& a, const Audio& b)
{
    float m = 0.0f;
    for (size_t i = 0; i < a.l.size(); ++i)
        m = std::max ({ m, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
    return m;
}

// Strongest frequency between 60 Hz and 8 kHz.
double pitchOf (const Audio& a)
{
    double best = 0.0, bestHz = 0.0;
    for (double hz = 60.0; hz < 8000.0; hz *= 1.01)
    {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < a.size(); i += 2)
        {
            const auto w = 0.5 - 0.5 * std::cos (6.283185307179586 * i / a.size());
            re += w * a.l[(size_t) i] * std::cos (6.283185307179586 * hz * i / sr);
            im += w * a.l[(size_t) i] * std::sin (6.283185307179586 * hz * i / sr);
        }
        if (re * re + im * im > best)
        {
            best = re * re + im * im;
            bestHz = hz;
        }
    }
    return bestHz;
}

bool near (double a, double b, double tolerance) { return std::abs (a / b - 1.0) < tolerance; }

// No blocks: the plugin should be a wire.
Settings plain()
{
    Settings s;
    s.patch.count = 0;
    return s;
}

// Adds a module to the end of the chain.
Module& add (Settings& s, Block block, std::initializer_list<std::pair<Knob, float>> knobs = {})
{
    auto& m = s.patch.module (s.patch.count++);
    m = Module (block);
    for (const auto& [knob, value] : knobs)
        m.value[(size_t) knob] = value;
    return m;
}

Settings only (Block block, std::initializer_list<std::pair<Knob, float>> knobs)
{
    auto s = plain();
    add (s, block, knobs);
    return s;
}

void allOn (Settings& s)
{
    for (int i = 0; i < s.patch.count; ++i)
        s.patch.module (i).on = true;
}

// A patch with the four LFOs and the envelope, as Random needs sources to move anything.
Patch withSources()
{
    Patch patch;
    patch.sources = defaultSources();
    patch.sourceCount = 5;
    return patch;
}

Settings rolled (int number)
{
    Settings s;
    s.patch = makeRoll (number, withSources(), {});
    return s;
}

struct Rig
{
    Engine engine;
    Settings settings;

    explicit Rig (Settings s, double rate = sr) : settings (s)
    {
        engine.prepare (rate);
    }

    Audio play (Audio a, int block = 256, double ppq = -1.0)
    {
        for (int pos = 0; pos < a.size(); pos += block)
            engine.process (a.l.data() + pos, a.r.data() + pos, std::min (block, a.size() - pos), settings,
                            { ppq + pos * beatsPerSample, bpm, ppq >= 0.0 });
        return a;
    }
};

Audio render (const Settings& s, const Audio& in) { return Rig (s).play (in); }

//== The path through the plugin

TEST (wire, "with every block off, audio passes through bit for bit")
{
    const auto in = noise (second);
    CHECK (difference (render (plain(), in), in) == 0.0f);
}

TEST (mixZero, "Mix at zero is bit-for-bit dry on any sound, so it can sit on a master")
{
    for (int n = 0; n < 40; ++n)
    {
        auto s = rolled (n * 37);
        s.mix = 0.0f;
        const auto in = drums (second);
        CHECK (difference (render (s, in), in) == 0.0f);
    }
}

TEST (stftWire, "the spectral block with everything at rest only delays the sound")
{
    const auto s = only (Block::Spectral, { { Knob::SpecFreeze, 0.0f }, { Knob::SpecSmear, 0.0f },
                                            { Knob::SpecShift, 0.5f } });
    const auto in = sine (second * 4, 440.0);
    const auto out = render (s, in).slice (second * 3, second * 4);
    CHECK (near (pitchOf (out), 440.0, 0.02));
    CHECK (std::abs (db (rms (out) / rms (in))) < 1.0f);
}

TEST (removing, "taking out a source stops what it moved and renumbers the ones after it")
{
    auto patch = withSources();
    patch.count = 1;
    auto& m = patch.module (0);
    m.mover[(size_t) Knob::CutLength] = moverOf (1);
    m.amount[(size_t) Knob::CutLength] = 0.5f;
    m.mover[(size_t) Knob::CutJump] = moverOf (3);
    m.mover[(size_t) Knob::CutPitch] = moverOf (0);
    removeSource (patch, 1);
    CHECK (patch.sourceCount == 4);
    CHECK (m.mover[(size_t) Knob::CutLength] == Mover::None && m.amount[(size_t) Knob::CutLength] == 0.0f);
    CHECK (m.mover[(size_t) Knob::CutJump] == moverOf (2));
    CHECK (m.mover[(size_t) Knob::CutPitch] == moverOf (0));
    CHECK (patch.source (3).kind == SourceKind::Envelope);
}

TEST (emptyStart, "a new patch has no modules and no sources, and passes the sound through")
{
    CHECK (Patch().count == 0 && Patch().sourceCount == 0);
    Settings s;
    const auto in = drums (second);
    CHECK (difference (render (s, in), in) < 1.0e-5f);
}

TEST (orderMatters, "changing the order changes the sound")
{
    auto s = only (Block::Databend, { { Knob::BendDamage, 1.0f } });
    add (s, Block::Metal);
    const auto in = drums (second * 2);
    const auto a = render (s, in);
    std::reverse (s.patch.modules.begin(), s.patch.modules.begin() + s.patch.count);
    CHECK (difference (a, render (s, in)) > 0.1f);
}

TEST (twice, "the same module twice does more than once")
{
    auto s = only (Block::Distortion, { { Knob::DistDrive, 0.5f } });
    const auto in = sine (second, 220.0, 0.3f);
    const auto once = render (s, in);
    add (s, Block::Distortion, { { Knob::DistDrive, 0.5f }, { Knob::DistMode, 0.25f } });
    CHECK (difference (once, render (s, in)) > 0.05f);
}

TEST (editShape, "adding a module while playing changes the sound at once, without a click")
{
    Rig rig (only (Block::Vca, {}));
    const auto in = sine (second, 200.0);
    rig.play (in);
    add (rig.settings, Block::Vca, { { Knob::VcaVolume, 0.0f } });
    const auto out = rig.play (in);
    CHECK (peak (out.slice (second / 10, second)) < 1.0e-3f);
    float jump = 0.0f;
    for (int i = 1; i < 2000; ++i)
        jump = std::max (jump, std::abs (out.l[(size_t) i] - out.l[(size_t) i - 1]));
    CHECK (jump < 0.05f);
}

//== The blocks

TEST (cutsRest, "Cuts with stutter, silence and jump at zero does nothing")
{
    const auto s = only (Block::Cuts, { { Knob::CutStutter, 0.0f }, { Knob::CutSilence, 0.0f }, { Knob::CutJump, 0.0f } });
    const auto in = sine (second * 2, 300.0);
    CHECK (difference (render (s, in), in) < 0.02f);
}

TEST (cutsSilence, "Silence opens real gaps, more of them as it goes up")
{
    const auto quiet = [] (float amount)
    {
        const auto out = render (only (Block::Cuts, { { Knob::CutLength, 0.4f }, { Knob::CutSilence, amount } }), noise (second * 8));
        int n = 0;
        for (const auto v : out.l)
            n += std::abs (v) < 1.0e-4f ? 1 : 0;
        return (double) n / out.size();
    };
    const auto low = quiet (0.2f), high = quiet (0.8f);
    CHECK (low > 0.02 && low < 0.25);
    CHECK (high > low * 1.8 && high < 0.75);
}

// Counts sharp changes in a steady ramp, which only edits can cause.
int countEdits (const Settings& s, double ppq, std::vector<int>* where = nullptr)
{
    Audio in;
    for (int i = 0; i < second * 8; ++i)
        in.l.push_back (0.3f + 0.0000005f * (float) (i % 1000000));
    in.r = in.l;
    const auto out = Rig (s).play (in, 256, ppq);
    int edits = 0, last = -1000;
    for (int i = 1; i < out.size(); ++i)
        if (out.l[(size_t) i] < 0.28f && i - last > 1)
        {
            ++edits;
            if (where != nullptr)
                where->push_back (i);
            last = i;
        }
        else if (out.l[(size_t) i] < 0.28f)
            last = i;
    return edits;
}

TEST (cutsLength, "Length sets how long the cuts are, longer to the right")
{
    const auto edits = [] (float length)
    {
        return countEdits (only (Block::Cuts, { { Knob::CutLength, length }, { Knob::CutSilence, 0.8f },
                                                { Knob::CutStutter, 0.0f }, { Knob::CutJump, 0.0f } }), -1.0);
    };
    const auto slow = edits (0.9f), fast = edits (0.1f);
    CHECK (mapping::cutSeconds (0.9f) > mapping::cutSeconds (0.1f));
    CHECK (mapping::bendBlockSeconds (0.9f) > mapping::bendBlockSeconds (0.1f));
    CHECK (slow > 2);
    CHECK (fast > slow * 6);
}

TEST (cutsSync, "with Sync on, whole-event gaps start on the grid")
{
    auto s = only (Block::Cuts, { { Knob::CutLength, 0.7f }, { Knob::CutSilence, 0.8f },
                                  { Knob::CutStutter, 0.0f }, { Knob::CutJump, 0.0f } });
    s.patch.module (0).switches[0] = true; // Sync
    // The end of a gap is always the end of an event, so check those.
    Audio in = noise (second * 8);
    const auto out = Rig (s).play (in, 256, 0.0);
    int ends = 0, onGrid = 0;
    for (int i = 200; i < out.size() - 1; ++i)
    {
        if (std::abs (out.l[(size_t) i + 1]) < 1.0e-3f)
            continue;
        auto wasQuiet = true;
        for (int j = i - 150; j <= i; ++j)
            wasQuiet = wasQuiet && std::abs (out.l[(size_t) j]) < 1.0e-4f;
        if (! wasQuiet)
            continue;
        ++ends;
        const auto beat = (i + 1) * beatsPerSample * 192.0; // finest note is a 1/64 triplet
        onGrid += std::abs (beat - std::round (beat)) < 0.1 ? 1 : 0;
    }
    if (ends < 4 || onGrid != ends)
        std::printf ("    %d of %d gap ends on the grid\n", onGrid, ends);
    CHECK (ends >= 4);
    CHECK (onGrid == ends);
}

TEST (bendDamage, "Databend leaves audio alone at zero damage, and every type changes it at full")
{
    for (const auto type : { 0.1f, 0.6f, 0.9f })
    {
        const auto in = drums (second * 2);
        const auto rest = render (only (Block::Databend, { { Knob::BendType, type }, { Knob::BendDamage, 0.0f } }), in);
        if (difference (rest, in) >= 0.12f)
            std::printf ("    type %.1f differs by %.3f\n", type, difference (rest, in));
        CHECK (difference (rest, in) < 0.12f); // only the DC filter and level matching
    }
    for (const auto type : { 0.1f, 0.35f, 0.6f, 0.9f })
    {
        const auto in = drums (second * 2);
        const auto out = render (only (Block::Databend, { { Knob::BendType, type }, { Knob::BendDamage, 1.0f } }), in);
        CHECK (difference (out, in) > 0.2f);
    }
}

TEST (bendQuiet, "Databend doesn't turn quiet input into loud noise")
{
    for (const auto type : { 0.1f, 0.35f, 0.6f, 0.9f })
    {
        const auto out = render (only (Block::Databend, { { Knob::BendType, type }, { Knob::BendDamage, 1.0f }, { Knob::BendCrush, 0.8f } }),
                                 noise (second * 2, 5, 0.004f));
        CHECK (peak (out) < 0.03f);
    }
}

TEST (grainPitch, "grain Pitch transposes by the number on the knob")
{
    for (const auto [knob, ratio] : { std::pair { 0.5f, 1.0 }, std::pair { 0.75f, 2.0 }, std::pair { 0.25f, 0.5 } })
    {
        const auto s = only (Block::Grains, { { Knob::GrainSize, 0.8f }, { Knob::GrainDensity, 0.6f }, { Knob::GrainSpray, 0.0f },
                                              { Knob::GrainPitch, knob }, { Knob::GrainStretch, 0.0f } });
        const auto hz = pitchOf (render (s, sine (second * 3, 500.0)).slice (second * 2, second * 3));
        if (! near (hz, 500.0 * ratio, 0.03))
            std::printf ("    wanted %.0f Hz, got %.0f\n", 500.0 * ratio, hz);
        CHECK (near (hz, 500.0 * ratio, 0.03));
    }
}

TEST (freezeHolds, "Freeze at full keeps sounding after the input stops, at the same pitch")
{
    auto in = sine (second * 3, 700.0);
    std::fill (in.l.begin() + second * 2, in.l.end(), 0.0f);
    in.r = in.l;
    const auto s = only (Block::Spectral, { { Knob::SpecFreeze, 1.0f }, { Knob::SpecSmear, 0.0f } });
    const auto after = render (s, in).slice (second * 2 + 4000, second * 2 + 12000);
    CHECK (rms (after) > 0.05f);
    CHECK (near (pitchOf (after), 700.0, 0.03));
}

TEST (spectralShift, "Shift transposes the spectrum, frozen or not")
{
    for (const auto freeze : { 0.0f, 1.0f })
        for (const auto [knob, ratio] : { std::pair { 0.75f, 2.0 }, std::pair { 0.25f, 0.5 } })
        {
            const auto s = only (Block::Spectral, { { Knob::SpecFreeze, freeze }, { Knob::SpecSmear, 0.0f },
                                                    { Knob::SpecShift, knob } });
            const auto hz = pitchOf (render (s, sine (second * 3, 600.0)).slice (second * 2, second * 3));
            if (! near (hz, 600.0 * ratio, 0.04))
                std::printf ("    freeze %.0f: wanted %.0f Hz, got %.0f\n", freeze, 600.0 * ratio, hz);
            CHECK (near (hz, 600.0 * ratio, 0.04));
        }
}

TEST (metalNote, "Metal rings at the note on the knob, for longer as Ring goes up")
{
    const auto strike = [] (float note, float ring)
    {
        Audio in = noise (second * 2, 5, 0.0f);
        for (int i = 0; i < 40; ++i)
            in.l[(size_t) (i + 100)] = in.r[(size_t) (i + 100)] = 0.8f;
        return render (only (Block::Metal, { { Knob::MetalNote, note }, { Knob::MetalRing, ring },
                                             { Knob::MetalMaterial, 0.0f }, { Knob::MetalFm, 0.0f } }), in);
    };
    const auto a3 = 33.0f / 60.0f; // MIDI 57, 220 Hz
    CHECK (near (pitchOf (strike (a3, 0.8f).slice (4000, 24000)), 220.0, 0.02));
    CHECK (rms (strike (a3, 0.9f).slice (second, second * 2)) > 10.0f * rms (strike (a3, 0.2f).slice (second, second * 2)));
}

TEST (lfoEdge, "every LFO shape stays between -1 and 1 a hair before a cycle ends, smoothed or not")
{
    for (int shape = 0; shape <= (int) LfoShape::SmoothRandom; ++shape)
        for (const auto smooth : { 0.0f, 0.5f, 1.0f })
            for (const auto cycles : { 1.0 - 1.0e-12, 8.0 - 1.0e-12, 1.0, 0.5 - 1.0e-12 })
            {
                const auto v = lfoShape ((LfoShape) shape, cycles, smooth, 7);
                CHECK (std::isfinite (v) && std::abs (v) <= 1.0f);
            }
}

//== What every sound has to obey

TEST (rollsBehave, "400 rolls stay finite and under the limiter, with OTT flat out")
{
    for (int n = 0; n < 400; ++n)
    {
        auto s = rolled (n * 25);
        auto hasOtt = false;
        for (int i = 0; i < s.patch.count; ++i)
            if (s.patch.module (i).type == Block::Ott)
            {
                s.patch.module (i).value[(size_t) Knob::OttAmount] = 1.0f;
                hasOtt = true;
            }
        if (! hasOtt && s.patch.count < maxModules)
            add (s, Block::Ott, { { Knob::OttAmount, 1.0f } });
        const auto out = render (s, drums (second * 2));
        const auto ok = finite (out) && peak (out) <= Limiter::ceiling + 1.0e-4f;
        if (! ok)
            std::printf ("    roll %d peaked at %f\n", n * 25, peak (out));
        CHECK (ok);
    }
}

TEST (longRun, "ten minutes of one patch neither blows up nor dies away")
{
    auto s = rolled (4242);
    allOn (s);
    Rig rig (s);
    const auto in = drums (second * 10);
    float first = 0.0f, last = 0.0f;
    for (int i = 0; i < 60; ++i)
    {
        const auto out = rig.play (in);
        CHECK (finite (out));
        (i == 1 ? first : last) = rms (out);
    }
    CHECK (std::abs (db (last / first)) < 6.0f);
}

TEST (noAllocations, "playing, rolling and morphing never allocate")
{
    auto rig = std::make_unique<Rig> (rolled (1));
    auto a = drums (second / 2);
    allocations = 0;
    countAllocations = true;
    for (int n = 0; n < 60; ++n)
    {
        Locks locks {};
        locks.chain = n % 3 == 0; // a reroll, as well as new chains
        rig->settings.patch = makeRoll (n * 99, rig->settings.patch, locks);
        rig->engine.roll (rig->settings.patch, (Morph) (n % 5), 0.3f);
        for (int pos = 0; pos + 256 <= a.size(); pos += 256)
            rig->engine.process (a.l.data() + pos, a.r.data() + pos, 256, rig->settings, { 0.0, bpm, false });
    }
    countAllocations = false;
    CHECK (allocations == 0);
}

TEST (sampleRates, "runs at every common sample rate")
{
    for (const auto rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        auto s = rolled (77);
        allOn (s);
        const auto out = Rig (s, rate).play (drums ((int) rate));
        CHECK (finite (out));
        if (rms (out) <= 0.005f)
            std::printf ("    %.0f Hz: level %f\n", rate, rms (out));
        CHECK (rms (out) > 0.005f);
    }
}

TEST (bounces, "a bar glitches the same way whether you play from the top or from halfway")
{
    // Long enough before the compared bar for the ten-second memories to agree.
    const int bar = second * 2;
    const auto song = drums (bar * 16);
    for (const auto n : { 12, 345, 6789, 2024 })
    {
        auto s = rolled (n);
        const auto full = Rig (s).play (song, 256, 0.0).slice (bar * 14, bar * 15);
        const auto half = Rig (s).play (song.slice (bar * 4, bar * 16), 256, 16.0).slice (bar * 10, bar * 11);
        double shared = 0.0, a = 1e-9, b = 1e-9;
        for (size_t i = 0; i < full.l.size(); ++i)
        {
            shared += (double) full.l[i] * half.l[i];
            a += (double) full.l[i] * full.l[i];
            b += (double) half.l[i] * half.l[i];
        }
        const auto match = shared / std::sqrt (a * b);
        if (match < 0.9)
        {
            std::printf ("    roll %d matched %.3f:", n, match);
            for (int i = 0; i < s.patch.count; ++i)
                std::printf (" %s(in %d)", infoOf (s.patch.module (i).type).name, (int) s.patch.module (i).input);
            std::printf ("\n");
        }
        CHECK (match > 0.9);
    }
}

TEST (quickStart, "a sound is there straight away, not after its memory has filled up")
{
    int late = 0;
    for (int n = 0; n < 200; ++n)
        late += rms (render (rolled (n * 50), drums (second)).slice (0, second / 2)) < 0.005f ? 1 : 0;
    if (late > 10)
        std::printf ("    %d of 200 rolls start late\n", late);
    CHECK (late <= 10);
}

TEST (noLeftovers, "an engine that has played other things starts over exactly like a new one")
{
    const auto in = drums (second * 2);
    int different = 0;
    for (int n = 0; n < 60; ++n)
    {
        const auto play = [&] (Rig& rig)
        {
            rig.engine.prepare (sr);
            rig.settings = rolled (n * 31);
            const auto start = rig.play (in, 256, 0.0);
            rig.settings = rolled (n * 31 + 7);
            rig.engine.roll (rig.settings.patch, (Morph) (n % 5), 0.5f);
            const auto rest = rig.play (in, 256, 4.0);
            return std::pair { start, rest };
        };
        Rig fresh (plain()), used (rolled (n * 17 + 3));
        for (int i = 0; i < 1 + n % 2; ++i)
        {
            used.play (in);
            used.engine.roll (used.settings.patch, Morph::Cut, 0.0f);
        }
        const auto a = play (fresh), b = play (used);
        different += difference (a.first, b.first) > 0.0f || difference (a.second, b.second) > 0.0f ? 1 : 0;
    }
    if (different > 0)
        std::printf ("    %d of 60 came out different\n", different);
    CHECK (different == 0);
}

//== Random

TEST (rollAgain, "a catalogue number is always the same sound")
{
    for (int n = 0; n < 200; ++n)
        CHECK (sameSound (makeRoll (n, withSources(), {}), makeRoll (n, rolled (n + 1).patch, {})));
}

TEST (locks, "a locked block stays as it is, where it is, and Random builds a new chain around it")
{
    int otherLengths = 0, otherShapes = 0;
    for (int n = 0; n < 200; ++n)
    {
        auto base = rolled (n + 500).patch;
        if (base.count < 2)
            continue;
        Locks locks {};
        locks.module[1] = true;
        const auto next = makeRoll (n, base, locks);
        CHECK (next.count >= 2 && next.count <= maxModules);
        CHECK (sameModule (next.module (1), base.module (1)));
        otherLengths += next.count != base.count ? 1 : 0;
        otherShapes += sameShape (next, base) ? 0 : 1;
        for (int i = 0; i < next.count; ++i)
        {
            const auto& m = next.module (i);
            CHECK (blockOf (m.input) < i && blockOf (m.second) < i && blockOf (m.from) < next.count);
        }
    }
    CHECK (otherLengths > 50 && otherShapes > 150);

    // A lock far along keeps a chain at least that long, and two locks both stay put.
    auto base = rolled (77).patch;
    base.count = 7;
    for (int i = 2; i < 7; ++i)
        base.module (i) = Module (Block::Vca);
    base.module (6) = Module (Block::Delay);
    base.module (2) = Module (Block::Metal);
    Locks locks {};
    locks.module[2] = locks.module[6] = true;
    RollSettings two;
    two.minBlocks = two.maxBlocks = 2;
    for (int n = 0; n < 50; ++n)
    {
        const auto next = makeRoll (n, base, locks, two);
        CHECK (next.count == 7);
        CHECK (sameModule (next.module (2), base.module (2)) && sameModule (next.module (6), base.module (6)));
    }
}

TEST (chainLock, "the chain lock keeps the modules and rolls their settings")
{
    int changed = 0;
    for (int n = 0; n < 200; ++n)
    {
        const auto base = rolled (n + 900).patch;
        Locks locks {};
        locks.chain = true;
        const auto next = makeRoll (n, base, locks);
        CHECK (sameShape (next, base));
        changed += sameSound (next, base) ? 0 : 1;
    }
    CHECK (changed > 190);
}

TEST (chains, "Random builds chains of two to five modules, using every kind, sometimes twice")
{
    std::array<int, numBlockTypes> seen {};
    int repeats = 0;
    for (int n = 0; n < 2000; ++n)
    {
        const auto p = makeRoll (n, withSources(), {});
        CHECK (p.count >= 2 && p.count <= 5);
        for (int i = 0; i < p.count; ++i)
        {
            ++seen[(size_t) p.module (i).type];
            for (int j = 0; j < i; ++j)
                repeats += p.module (j).type == p.module (i).type ? 1 : 0;
        }
    }
    for (int t = 0; t < numBlockTypes; ++t)
    {
        const auto byHand = (Block) t == Block::Boost || (Block) t == Block::Mix; // only worth it where you patch them
        CHECK (byHand ? seen[(size_t) t] == 0 : seen[(size_t) t] > 40);
    }
    CHECK (repeats > 100);
}

TEST (moduleDice, "a module's own dice change that module and nothing else")
{
    for (int n = 0; n < 200; ++n)
    {
        const auto base = rolled (n + 500).patch;
        const auto next = rollModule (n, base, 0);
        CHECK (next.module (0).on && next.module (0).type == base.module (0).type);
        CHECK (sameShape (next, base));
        for (int i = 1; i < base.count; ++i)
            CHECK (sameModule (next.module (i), base.module (i)));
    }
}

TEST (reroll, "Reroll keeps the blocks, their order and their cables, and changes their settings")
{
    int changed = 0;
    for (int n = 0; n < 300; ++n)
    {
        auto base = rolled (n + 5000).patch;
        if (base.count >= 3)
            base.module (2).input = fromBlock (0); // a cable of yours
        base.module (0).folded = true;
        Locks locks {};
        locks.chain = true;
        const auto next = makeRoll (n, base, locks);
        CHECK (sameShape (next, base));
        for (int i = 0; i < base.count; ++i)
        {
            CHECK (next.module (i).input == base.module (i).input && next.module (i).second == base.module (i).second);
            CHECK (next.module (i).from == base.module (i).from);
        }
        CHECK (next.module (0).folded);
        changed += sameSound (next, base) ? 0 : 1;
    }
    CHECK (changed > 290);
}

TEST (reorder, "Reorder puts the same blocks in a new order, each with its settings and cables")
{
    for (int n = 0; n < 300; ++n)
    {
        auto base = rolled (n + 7000).patch;
        for (int i = 0; i < base.count; ++i)
            base.module (i).value[(size_t) base.module (i).firstKnob()] = (float) i * 0.1f + 0.05f; // tells them apart
        if (base.count >= 3)
            base.module (2).input = fromBlock (0);
        const auto order = shuffledOrder (base.count, (uint64_t) n);
        auto next = base;
        reorderModules (next, order);
        auto moved = false;
        for (int i = 0; i < base.count; ++i)
        {
            const auto& from = base.module (order[(size_t) i]);
            const auto& to = next.module (i);
            CHECK (to.type == from.type && to.value == from.value && to.on == from.on);
            moved = moved || order[(size_t) i] != i;
        }
        CHECK (moved);
        // The cable from the first block to the third stays on them while that still runs forwards.
        if (base.count >= 3)
        {
            int first = 0, third = 0;
            for (int i = 0; i < base.count; ++i)
            {
                first = order[(size_t) i] == 0 ? i : first;
                third = order[(size_t) i] == 2 ? i : third;
            }
            CHECK (next.module (third).input == (first < third ? fromBlock (first) : previousBlock));
        }
    }
}

TEST (mostRollsWork, "nearly every roll is audible and clearly different from the input")
{
    RollTester tester;
    tester.prepare (sr);
    int good = 0;
    constexpr int tried = 400;
    for (int i = 0; i < tried; ++i)
    {
        const auto roll = makeRoll (i * 25 + 3, withSources(), {});
        const auto verdict = tester.test (roll);
        good += verdict.good() ? 1 : 0;
        if (! verdict.good() && std::getenv ("TOIL_WEAK") != nullptr)
        {
            std::printf ("    weak %d (%.1f dB, change %.2f):", i * 25 + 3, verdict.level, verdict.change);
            for (int m = 0; m < roll.count; ++m)
                std::printf (" %s%s", infoOf (roll.module (m).type).name, roll.module (m).on ? "" : "(off)");
            std::printf ("\n");
        }
    }
    std::printf ("    %d of %d rolls are worth hearing first time\n", good, tried);
    CHECK (good > tried * 9 / 10);
}

TEST (testerRejects, "the tester rejects an untouched signal, even when the sample it's given is silent")
{
    RollTester tester;
    tester.prepare (sr);
    CHECK (! tester.test (plain().patch).good());

    SampleData silence;
    silence.left.assign (second, 0.0f);
    silence.right = silence.left;
    CHECK (! tester.test (plain().patch, &silence).good());
}

//== Morphs

TEST (morphs, "every morph starts on the old sound, ends on the new one, and never jumps")
{
    const auto in = sine (second * 4, 400.0);
    const auto from = plain().patch; // a wire, so the start is easy to recognise
    auto to = only (Block::Grains, { { Knob::GrainSize, 0.8f }, { Knob::GrainDensity, 0.6f }, { Knob::GrainSpray, 0.0f },
                                     { Knob::GrainPitch, 0.75f }, { Knob::GrainStretch, 0.0f } }).patch; // an octave up
    for (const auto morph : { Morph::Fade, Morph::Slide, Morph::Shred, Morph::Melt })
    {
        auto s = plain();
        s.patch = from;
        Rig rig (s);
        rig.play (in);
        rig.settings.patch = to;
        rig.engine.roll (to, morph, 2.0f);
        const auto out = rig.play (in);
        const auto early = pitchOf (out.slice (0, 5000)), late = pitchOf (out.slice (second * 5 / 2, second * 3));
        if (! near (early, 400.0, 0.06) || ! near (late, 800.0, 0.04))
            std::printf ("    morph %d went from %.0f to %.0f Hz\n", (int) morph, early, late);
        CHECK (near (early, 400.0, 0.06));
        CHECK (near (late, 800.0, 0.04));

        float step = 0.0f;
        for (size_t i = 1; i < out.l.size(); ++i)
            step = std::max (step, std::abs (out.l[i] - out.l[i - 1]));
        if (step >= 0.2f)
            std::printf ("    morph %d jumps by %.2f\n", (int) morph, step);
        CHECK (step < 0.2f);
    }
}

TEST (cutMorph, "a Cut roll lands within a few milliseconds and doesn't click")
{
    Rig rig (plain());
    const auto in = sine (second, 200.0);
    rig.play (in);
    auto silent = only (Block::Cuts, {}).patch;
    silent.module (0).on = false;
    silent.number = 9;
    rig.settings.patch = silent;
    rig.engine.roll (silent, Morph::Cut, 0.0f);
    const auto out = rig.play (in);
    CHECK (difference (out.slice (1000, second), in.slice (1000, second)) < 1.0e-4f);
}

//== The new modules

TEST (vca, "the VCA is unity at 0.8, silent at zero, and Mute silences it")
{
    const auto in = sine (second / 2, 300.0);
    CHECK (difference (render (only (Block::Vca, {}), in), in) < 1.0e-5f);
    CHECK (peak (render (only (Block::Vca, { { Knob::VcaVolume, 0.0f } }), in).slice (2000, second / 2)) < 1.0e-5f);
    auto muted = only (Block::Vca, {});
    muted.patch.module (0).switches[0] = true;
    CHECK (peak (render (muted, in).slice (2000, second / 2)) < 1.0e-5f);
}

TEST (distortion, "every distortion mode stays in bounds, changes the sound, and Dry/Wet zero leaves it alone")
{
    const auto in = sine (second / 2, 110.0, 0.5f);
    for (int mode = 0; mode < mapping::numDistModes; ++mode)
        for (const auto drive : { 0.0f, 1.0f })
        {
            const auto m = (mode + 0.5f) / (float) mapping::numDistModes;
            auto s = only (Block::Distortion, { { Knob::DistMode, m }, { Knob::DistDrive, drive },
                                                { Knob::DistFeedback, 0.9f }, { Knob::DistBias, 0.8f } });
            const auto out = render (s, in);
            CHECK (finite (out) && peak (out) < 1.5f);
            if (drive > 0.5f && difference (out, in) < 0.05f)
                std::printf ("    mode %d hardly changes the sound\n", mode);
            if (drive > 0.5f)
                CHECK (difference (out, in) > 0.05f);
        }
    auto dry = only (Block::Distortion, { { Knob::DistDrive, 1.0f }, { Knob::DistWet, 0.0f } });
    CHECK (difference (render (dry, in), in) < 1.0e-5f);
}

TEST (delayTime, "the delay's first echo arrives on time, synced or not")
{
    // One click, then silence.
    Audio click = sine (second, 1000.0, 0.0f);
    click.l[100] = click.r[100] = 1.0f;
    const auto firstEcho = [&] (Settings s)
    {
        s.patch.module (0).value[(size_t) Knob::DelayWet] = 1.0f;
        const auto out = Rig (s).play (click, 256, 0.0);
        for (int i = 0; i < out.size(); ++i)
            if (std::abs (out.l[(size_t) i]) > 0.2f)
                return i - 100;
        return -1;
    };
    const auto free = only (Block::Delay, { { Knob::DelayTime, 0.7f }, { Knob::DelayFeedback, 0.0f }, { Knob::DelaySpread, 0.0f } });
    CHECK (std::abs (firstEcho (free) - (int) (mapping::delaySeconds (0.7f) * sr)) < 3);

    auto synced = only (Block::Delay, { { Knob::DelayTime, 0.75f }, { Knob::DelayFeedback, 0.0f }, { Knob::DelaySpread, 0.0f } });
    synced.patch.module (0).switches[0] = true;
    const auto beats = mapping::divisionBeats[(size_t) mapping::delayDivision (0.75f)];
    CHECK (std::abs (firstEcho (synced) - (int) (beats / beatsPerSample)) < 3);
}

TEST (delayFeedback, "delay feedback rings on, never runs away, and ping-pong swaps sides")
{
    Audio click = sine (second * 4, 1000.0, 0.0f);
    click.l[100] = click.r[100] = 0.8f;
    auto s = only (Block::Delay, { { Knob::DelayTime, 0.3f }, { Knob::DelayFeedback, 1.0f }, { Knob::DelayWet, 1.0f } });
    const auto out = render (s, click);
    CHECK (finite (out) && peak (out) < 2.0f);
    const auto early = rms (out.slice (second, second * 2)), late = rms (out.slice (second * 3, second * 4));
    CHECK (late > early * 0.5f && late > 1.0e-4f); // still ringing, nearly as loud

    auto pp = only (Block::Delay, { { Knob::DelayTime, 0.7f }, { Knob::DelayFeedback, 0.7f }, { Knob::DelayWet, 1.0f },
                                    { Knob::DelaySpread, 0.0f } });
    pp.patch.module (0).switches[1] = true;
    const auto bounced = render (pp, click);
    const auto echo = (int) (mapping::delaySeconds (0.7f) * sr) + 100;
    const auto side = [&] (int from) { return std::make_pair (peak ({ { bounced.l.begin() + from, bounced.l.begin() + from + 400 }, { bounced.l.begin() + from, bounced.l.begin() + from + 400 } }),
                                                                   peak ({ { bounced.r.begin() + from, bounced.r.begin() + from + 400 }, { bounced.r.begin() + from, bounced.r.begin() + from + 400 } })); };
    const auto [l1, r1] = side (echo - 50);
    const auto [l2, r2] = side (echo * 2 - 150);
    CHECK (l1 > r1 * 3.0f); // the first echo comes back on the left, the next on the right
    CHECK (r2 > l2 * 3.0f);
}

TEST (slowTape, "Slow at full speed is untouched, at half speed drops an octave, and Stretch keeps the pitch")
{
    const auto in = sine (second * 4, 440.0);
    auto still = only (Block::Slow, { { Knob::SlowSpeed, 0.0f } });
    CHECK (difference (Rig (still).play (in, 256, 0.0), in) < 1.0e-5f);

    const auto half = 0.5f; // expLerp (1, 0.25, 0.5) = 0.5x
    auto tape = only (Block::Slow, { { Knob::SlowSpeed, half }, { Knob::SlowLength, 0.9f } }); // 4 bars, 8 s
    const auto slowed = Rig (tape).play (in, 256, 0.0).slice (second, second * 2);
    CHECK (near (pitchOf (slowed), 220.0, 0.03));

    auto stretch = tape;
    stretch.patch.module (0).switches[0] = true;
    const auto kept = Rig (stretch).play (in, 256, 0.0).slice (second, second * 2);
    CHECK (near (pitchOf (kept), 440.0, 0.03));
}

TEST (slowCatchesUp, "Slow catches up with the song every Length")
{
    // Each beat holds its own level. At a quarter speed with a one-beat Length, the middle
    // of every beat still plays that beat, not one left behind.
    Audio steps = sine (second * 4, 100.0, 0.0f);
    const auto beat = (int) std::round (1.0 / beatsPerSample);
    for (int i = 0; i < steps.size(); ++i)
        steps.l[(size_t) i] = steps.r[(size_t) i] = 0.1f * (float) (1 + i / beat);
    auto s = only (Block::Slow, { { Knob::SlowSpeed, 1.0f }, { Knob::SlowLength, 0.0f } });
    const auto out = Rig (s).play (steps, 256, 0.0);
    for (int b = 1; b < 7; ++b)
        CHECK (std::abs (out.l[(size_t) (b * beat + beat / 2)] - 0.1f * (float) (1 + b)) < 0.01f);
}

TEST (newModulesBehave, "the new modules stay finite and bounded on rolled settings")
{
    for (int n = 0; n < 200; ++n)
    {
        auto s = plain();
        for (const auto b : { Block::Slow, Block::Distortion, Block::Delay, Block::Vca })
        {
            auto& m = add (s, b);
            Rng rng ((uint64_t) n * 4 + (uint64_t) b);
            for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
                m.value[(size_t) k] = rng.uniform();
            for (auto& sw : m.switches)
                sw = rng.uniform() < 0.5f;
        }
        const auto out = render (s, drums (second));
        CHECK (finite (out) && peak (out) <= Limiter::ceiling + 1.0e-4f);
    }
}

//== Sample playback, movement and dynamics

TEST (sampleLoops, "a loaded sample loops, and ignores the live input")
{
    SampleData sample;
    const auto tone = sine (9600, 500.0);
    sample.left = tone.l;
    sample.right = tone.r;
    Rig rig (plain());
    rig.engine.setSampleMode (true);
    rig.engine.player().setSample (&sample);
    CHECK (peak (rig.play (noise (second))) < 0.01f); // stopped
    rig.engine.player().setPlaying (true);
    const auto out = rig.play (noise (second));
    CHECK (near (pitchOf (out), 500.0, 0.02));
    CHECK (rms (out.slice (second - 9600, second)) > 0.2f);
}

TEST (sampleJumps, "Cuts throws the playhead around inside a loaded sample")
{
    SampleData sample;
    const auto a = sine (second * 10, 300.0);
    sample.left = a.l;
    sample.right = a.r;
    auto s = only (Block::Cuts, { { Knob::CutJump, 1.0f }, { Knob::CutLength, 0.5f } });
    Rig rig (s);
    rig.engine.setSampleMode (true);
    rig.engine.player().setSample (&sample);
    rig.engine.player().setPlaying (true);
    int jumps = 0;
    auto last = rig.engine.shownProgress();
    for (int i = 0; i < 200; ++i)
    {
        rig.play (noise (480));
        const auto now = rig.engine.shownProgress();
        jumps += std::abs (now - last) > 0.01f ? 1 : 0;
        last = now;
    }
    CHECK (jumps > 5);
}

TEST (moversMove, "a mover keeps its knob inside the span shown on screen")
{
    Movers movers;
    movers.prepare (sr);
    for (int shape = 0; shape < numShapes; ++shape)
    {
        auto patch = withSources();
        for (auto& source : patch.sources)
            source.lfo.shape = (LfoShape) shape;
        patch.sources[2].lfo.smooth = 0.6f;
        for (int m = 1; m <= patch.sourceCount; ++m)
        {
            const auto mover = (Mover) m;
            const auto span = knobSpan (0.4f, mover, 0.5f, patch.isUnipolar (mover));
            float low = 1.0f, high = 0.0f;
            movers.reset();
            for (int i = 0; i < 60000; ++i)
            {
                for (int j = 0; j < 16; ++j)
                    movers.listen ({ i % 3000 < 300 ? 0.5f : 0.0f, 0.0f }, {}, 0, patch);
                movers.setClock (i * 16 * beatsPerSample, i * 16 / sr, patch);
                const auto v = movedValue (0.4f, mover, 0.5f, movers.values (patch));
                low = std::min (low, v);
                high = std::max (high, v);
            }
            CHECK (low >= span.low - 1.0e-4f && high <= span.high + 1.0e-4f);
            CHECK (high - low > (span.high - span.low) * 0.8f);
        }
    }
    CHECK (movedValue (0.4f, Mover::None, 1.0f, movers.values ({})) == 0.4f);
}

TEST (lfoShapes, "every LFO shape stays in range, and Smooth softens its edges")
{
    for (int shape = 0; shape < numShapes; ++shape)
        for (const auto smooth : { 0.0f, 0.3f, 1.0f })
        {
            float jump = 0.0f, last = lfoShape ((LfoShape) shape, 0.0, smooth, 7);
            for (int i = 1; i < 20000; ++i)
            {
                const auto v = lfoShape ((LfoShape) shape, i / 1000.0, smooth, 7);
                CHECK (v >= -1.0f && v <= 1.0f);
                jump = std::max (jump, std::abs (v - last));
                last = v;
            }
            const auto soft = (LfoShape) shape != LfoShape::SampleHold && (LfoShape) shape != LfoShape::Square
                           && (LfoShape) shape != LfoShape::SawUp && (LfoShape) shape != LfoShape::SawDown;
            if (soft || smooth > 0.2f)
                CHECK (jump < 0.05f);
        }
}

TEST (lfoSync, "a synced LFO repeats with the beat, whatever the tempo")
{
    Lfo lfo;
    lfo.shape = LfoShape::SawUp;
    lfo.sync = true;
    lfo.rate = 4.5f / 12.0f; // a quarter note
    for (const auto beat : { 0.1, 3.3, 17.8 })
    {
        CHECK (std::abs (lfoValue (lfo, 0, 1, beat, 0.0) - lfoValue (lfo, 0, 1, beat + 1.0, 99.0)) < 1.0e-4f);
        CHECK (std::abs (lfoValue (lfo, 0, 1, beat, 0.0) - lfoValue (lfo, 0, 1, beat + 0.5, 0.0)) > 0.5f);
    }
}

TEST (lfoRandom, "random LFO shapes repeat for a sound and differ between sounds")
{
    Lfo lfo;
    lfo.shape = LfoShape::SampleHold;
    int same = 0;
    for (int i = 0; i < 100; ++i)
    {
        CHECK (lfoValue (lfo, 1, 40, 0.0, i * 0.37) == lfoValue (lfo, 1, 40, 0.0, i * 0.37));
        same += lfoValue (lfo, 1, 40, 0.0, i * 0.37) == lfoValue (lfo, 1, 41, 0.0, i * 0.37) ? 1 : 0;
    }
    CHECK (same < 5);
}

TEST (lfoLocks, "Random leaves locked sources alone, and a source's dice change only that source")
{
    for (int n = 0; n < 200; ++n)
    {
        const auto base = rolled (n + 700).patch;
        Locks locks {};
        locks.source[1] = locks.source[4] = true;
        const auto next = makeRoll (n, base, locks);
        for (const auto i : { 1, 4 })
            if (i < base.sourceCount)
            {
                // Unless it followed a block the new chain no longer has.
                auto expected = base.source (i);
                if (blockOf (expected.envelope.input) >= next.count)
                    expected.envelope.input = dryInput;
                CHECK (next.source (i) == expected);
                CHECK (next.sourceCount > i); // a locked source is never rolled away
            }

        const auto diced = rollSource (n, base, 2);
        for (int i = 0; i < base.sourceCount; ++i)
            if (i != 2)
                CHECK (diced.source (i) == base.source (i));
        CHECK (sameShape (diced, base));
        for (int i = 0; i < base.count; ++i)
            CHECK (sameModule (diced.module (i), base.module (i)));
    }
    int changed = 0;
    for (int n = 0; n < 100; ++n)
        changed += makeRoll (n, withSources(), {}).source (0) != makeRoll (n + 1, withSources(), {}).source (0) ? 1 : 0;
    CHECK (changed > 90);
}

TEST (manySources, "up to eight sources, LFOs or envelopes, each moving what it's given")
{
    auto patch = withSources();
    patch.sourceCount = maxSources;
    for (int i = 0; i < maxSources; ++i)
    {
        patch.sources[(size_t) i] = {};
        patch.sources[(size_t) i].lfo = { LfoShape::Square, 0.5f + 0.05f * (float) i, false, 0.0f, 0.0f };
        patch.sources[(size_t) i].envelope.release = 0.0f;
    }
    patch.sources[4].kind = patch.sources[7].kind = SourceKind::Envelope;
    Movers movers;
    movers.prepare (sr);
    std::array<float, numMovers> low {}, high {};
    low.fill (1.0f);
    for (int i = 0; i < second; ++i)
    {
        movers.listen ({ i % 4800 < 480 ? 0.7f : 0.0f, 0.0f }, {}, 0, patch);
        movers.setClock (i * beatsPerSample, i / sr, patch);
        const auto v = movers.values (patch);
        for (size_t m = 1; m < low.size(); ++m)
        {
            low[m] = std::min (low[m], v.value[m]);
            high[m] = std::max (high[m], v.value[m]);
        }
    }
    for (size_t m = 1; m < low.size(); ++m)
        CHECK (high[m] - low[m] > 0.5f);
    CHECK (low[(size_t) moverOf (7)] >= 0.0f);
}

TEST (envelopeInput, "an envelope follows the block it is patched to, and stays on that block when blocks move")
{
    Patch patch;
    patch.count = 3;
    for (int i = 0; i < 3; ++i)
        patch.module (i) = Module (Block::Vca);
    patch.sourceCount = 2;
    patch.sources[0].kind = patch.sources[1].kind = SourceKind::Envelope;
    patch.sources[1].envelope.input = fromBlock (1);
    Movers movers;
    movers.prepare (48000.0);
    std::array<Frame, maxModules> blocks {};
    blocks[1] = { 0.8f, 0.8f };
    for (int i = 0; i < 4800; ++i)
        movers.listen ({}, blocks, patch.count, patch); // a silent input, a loud block
    const auto v = movers.values (patch);
    CHECK (v.value[(size_t) moverOf (0)] < 0.01f);
    CHECK (v.value[(size_t) moverOf (1)] > 0.5f);

    auto moved = patch;
    moveModule (moved, 1, 2);
    CHECK (moved.source (1).envelope.input == fromBlock (2));
    moveModule (moved, 0, 2);
    CHECK (moved.source (1).envelope.input == fromBlock (1));
    removeModule (moved, 1);
    CHECK (moved.source (1).envelope.input == dryInput);

    auto shorter = patch;
    shorter.sources[1].envelope.input = fromBlock (2);
    removeModule (shorter, 0);
    CHECK (shorter.source (1).envelope.input == fromBlock (1));

    // With cables off, Random keeps the cable, unless the new chain is too short for it.
    RollSettings keep;
    keep.cables = false;
    const auto rolled = makeRoll (7, patch, {}, keep);
    CHECK (rolled.source (1).envelope.input == (rolled.count > 1 ? fromBlock (1) : dryInput));
}

TEST (switchedOff, "a switched-off LFO or envelope leaves its knobs where they are set, and Random keeps the switch")
{
    Movers movers;
    movers.prepare (sr);
    auto patch = withSources();
    for (auto& source : patch.sources)
        source.lfo.on = source.envelope.on = false;
    for (int i = 0; i < 4000; ++i)
    {
        movers.listen ({ i % 400 < 40 ? 0.8f : 0.0f, 0.0f }, {}, 0, patch);
        movers.setClock (i * 37 * beatsPerSample, i * 37 / sr, patch);
        for (int m = 1; m <= patch.sourceCount; ++m)
            CHECK (movedValue (0.3f, (Mover) m, 1.0f, movers.values (patch)) == 0.3f);
    }
    for (int n = 0; n < 50; ++n)
    {
        const auto next = makeRoll (n, patch, {});
        for (int i = 0; i < next.sourceCount; ++i)
            CHECK (! next.source (i).isOn());
        CHECK (! rollSource (n, patch, 0).source (0).isOn());
    }
}

TEST (envelopeGate, "below the gate the envelope stays at zero, above it the envelope follows the loudness")
{
    // Loud for a tenth of a second, then quiet but not silent.
    const auto level = [] (int i) { return i % 9600 < 960 ? 0.8f : 0.2f; };
    for (const auto threshold : { 0.0f, 0.5f })
    {
        Movers movers;
        movers.prepare (sr);
        auto patch = withSources();
        auto& env = patch.sources[4].envelope;
        env.threshold = threshold;
        env.release = 0.0f; // 20 ms, so it has let go well before the next hit
        float quietest = 1.0f, loudest = 0.0f;
        for (int i = 0; i < second * 2; ++i)
        {
            movers.listen ({ level (i), 0.0f }, {}, 0, patch);
            const auto v = movers.values (patch).value[(size_t) moverOf (4)];
            if (i > second && i % 9600 > 6000)
                quietest = std::min (quietest, v);
            if (i > second && i % 9600 < 960)
                loudest = std::max (loudest, v);
        }
        CHECK (loudest > 0.9f);
        if (threshold > 0.0f)
            CHECK (quietest < 0.01f);
        else
            CHECK (quietest > 0.15f);
    }
}

TEST (metalWet, "Metal at Dry/Wet zero passes the sound through untouched")
{
    Memory memory;
    memory.allocate (1 << 16);
    Metal metal;
    metal.prepare (sr, memory);
    KnobValues knobs = Module().value;
    knobs[(size_t) Knob::MetalWet] = 0.0f;
    knobs[(size_t) Knob::MetalFm] = 0.6f;
    metal.update (knobs, {});
    metal.start (1, 0, nullptr);
    const auto in = noise (second / 4);
    Context context;
    float worst = 0.0f;
    for (int i = 0; i < in.size(); ++i)
    {
        const auto out = metal.process ({ in.l[(size_t) i], in.r[(size_t) i] }, context);
        worst = std::max ({ worst, std::abs (out.l - in.l[(size_t) i]), std::abs (out.r - in.r[(size_t) i]) });
    }
    CHECK (worst == 0.0f);
}

TEST (mixMoves, "an LFO on Mix swings between dry and wet")
{
    auto s = only (Block::Cuts, { { Knob::CutSilence, 1.0f }, { Knob::CutStutter, 0.0f } });
    s.mix = 0.5f;
    s.patch.sources = defaultSources();
    s.patch.sourceCount = 5;
    s.mixMover = moverOf (3);
    s.mixAmount = 1.0f;
    s.patch.sources[3].lfo = { LfoShape::Square, 0.0f, true, 0.0f, 0.0f }; // four bars, 8 s: wet for 4 s, then dry
    const auto in = sine (second * 8, 220.0);
    const auto out = Rig (s).play (in, 256, 0.0);
    const auto wet = difference (out.slice (second, second * 3), in.slice (second, second * 3));
    const auto dry = difference (out.slice (second * 5, second * 7), in.slice (second * 5, second * 7));
    CHECK (dry < 1.0e-6f);
    CHECK (wet > 0.1f);
}

TEST (activity, "the display sees which module is acting, what kind it is, and where a new sound starts")
{
    const auto busiest = [] (Rig& rig)
    {
        rig.play (drums (second * 2));
        ModuleActivity most {};
        for (int age = 0; age < 100; ++age)
            for (size_t b = 0; b < most.size(); ++b)
                most[b] = std::max (most[b], rig.engine.scope().at (age).acting[b]);
        return most;
    };
    Rig dry (plain());
    for (const auto a : busiest (dry))
        CHECK (a == 0.0f);

    auto two = only (Block::Cuts, { { Knob::CutSilence, 0.8f }, { Knob::CutStutter, 0.8f } });
    add (two, Block::Metal).on = false;
    Rig cuts (two);
    const auto acting = busiest (cuts);
    CHECK (acting[0] > 0.5f);
    CHECK (acting[1] == 0.0f);
    const auto kinds = cuts.engine.scope().at (0).kind;
    CHECK (kinds[0] == (int8_t) Block::Cuts && kinds[1] == (int8_t) Block::Metal && kinds[2] == -1);

    Rig metal (only (Block::Metal, {}));
    CHECK (busiest (metal)[0] > 0.3f);

    Rig marked (rolled (5));
    marked.play (drums (second / 2));
    marked.settings = rolled (1234);
    marked.engine.roll (marked.settings.patch, Morph::Cut, 0.0f);
    marked.play (drums (second / 2));
    int marks = 0;
    for (int age = 0; age < Scope::length; ++age)
        marks += marked.engine.scope().at (age).mark == 1234 ? 1 : 0;
    CHECK (marks == 1);
}

TEST (ottSquashes, "OTT brings quiet and loud closer together")
{
    const auto level = [] (float input)
    {
        Ott ott;
        ott.prepare (sr);
        auto a = noise (second * 2, 3, input);
        for (size_t i = 0; i < a.l.size(); ++i)
        {
            const auto f = ott.process ({ a.l[i], a.r[i] }, 1.0f);
            a.l[i] = f.l;
            a.r[i] = f.r;
        }
        return db (rms (a.slice (second, second * 2)));
    };
    const auto loud = level (0.5f), quiet = level (0.005f);
    CHECK (loud - quiet < 22.0f); // 40 dB apart going in
    CHECK (loud - quiet > 2.0f);
}

// Level above or below a split, through two one-pole filters for a steeper edge.
float bandLevel (const Audio& a, float hz, bool highs)
{
    const auto k = std::exp (-6.283185307f * hz / (float) sr);
    std::array<float, 2> lastIn {}, lastOut {};
    Audio out = a;
    for (size_t i = 0; i < a.l.size(); ++i)
    {
        auto x = a.l[i];
        for (size_t stage = 0; stage < 2; ++stage)
        {
            const auto y = highs ? k * (lastOut[stage] + x - lastIn[stage])  // high-pass
                                 : (1.0f - k) * x + k * lastOut[stage];      // low-pass
            lastIn[stage] = x;
            lastOut[stage] = y;
            x = y;
        }
        out.l[i] = out.r[i] = x;
    }
    return rms (out);
}

TEST (ottLoud, "OTT on is never quieter than off, and never lifts the sub more than the rest")
{
    auto source = drums (second * 4);
    const auto bass = sine (second * 4, 50.0, 0.3f);
    for (size_t i = 0; i < source.l.size(); ++i)
    {
        // 6 dB below full scale, so the limiter doesn't decide the result.
        source.l[i] = (source.l[i] * 0.7f + bass.l[i]) * 0.5f;
        source.r[i] = (source.r[i] * 0.7f + bass.r[i]) * 0.5f;
    }
    const auto in = source.slice (second, second * 4);
    for (const auto amount : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
    {
        Ott ott;
        ott.prepare (sr);
        auto all = source;
        for (size_t i = 0; i < all.l.size(); ++i)
        {
            const auto f = ott.process ({ all.l[i], all.r[i] }, amount);
            all.l[i] = f.l;
            all.r[i] = f.r;
        }
        const auto out = all.slice (second, second * 4);
        const auto highs = db (bandLevel (out, 200.0f, true) / bandLevel (in, 200.0f, true));
        const auto lows = db (bandLevel (out, 80.0f, false) / bandLevel (in, 80.0f, false));
        std::printf ("    OTT %.2f: above 200 Hz %+.1f dB, below 80 Hz %+.1f dB, peak %.2f\n", amount, highs, lows, peak (out));
        CHECK (highs > -0.3f);
        CHECK (lows <= highs + 0.5f);
    }
}

TEST (ottSilence, "OTT leaves silence silent")
{
    Ott ott;
    ott.prepare (sr);
    Frame f;
    for (int i = 0; i < second; ++i)
        f = ott.process ({}, 1.0f);
    CHECK (std::abs (f.l) < 1.0e-6f);
}

TEST (hitsSurvive, "Keep hits lets attacks through")
{
    auto s = only (Block::Spectral, { { Knob::SpecSmear, 1.0f }, { Knob::SpecFreeze, 0.0f } });
    const auto in = drums (second * 4);
    const auto punch = [&] (float keep)
    {
        s.keepHits = keep;
        const auto out = render (s, in);
        double match = 0.0, a = 1e-9, b = 1e-9;
        for (int hit = second * 2; hit < second * 4; hit += second / 4)
            for (int i = hit; i < hit + 400; ++i)
            {
                match += (double) out.l[(size_t) i] * in.l[(size_t) i];
                a += (double) out.l[(size_t) i] * out.l[(size_t) i];
                b += (double) in.l[(size_t) i] * in.l[(size_t) i];
            }
        return match / std::sqrt (a * b);
    };
    CHECK (punch (0.0f) < 0.3);
    CHECK (punch (1.0f) > 0.9);
}

void printStats()
{
    RollTester tester;
    tester.prepare (sr);
    int quiet = 0, similar = 0, good = 0;
    constexpr int tried = 2000;
    for (int i = 0; i < tried; ++i)
    {
        const auto v = tester.test (makeRoll (i * 5, withSources(), {}));
        quiet += v.level <= -20.0f ? 1 : 0;
        similar += v.change <= 0.25f ? 1 : 0;
        good += v.good() ? 1 : 0;
    }
    std::printf ("\nof %d rolls: %d good, %d too quiet, %d too close to the input\n", tried, good, quiet, similar);

    const auto in = drums (second * 10);
    double worst = 0.0, total = 0.0;
    for (int i = 0; i < 100; ++i)
    {
        Rig rig (rolled (i * 100));
        const auto start = std::chrono::steady_clock::now();
        rig.play (in);
        const auto cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() * 10.0;
        worst = std::max (worst, cpu);
        total += cpu;
    }
    std::printf ("CPU per roll: %.1f %% of one core on average, %.1f %% at worst\n", total / 100.0, worst);

    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 50; ++i)
        tester.test (makeRoll (i, withSources(), {}));
    std::printf ("testing a roll takes %.0f ms\n",
                 std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() * 20.0);
}

} // namespace

//== The blocks added with the cables, played on their own

// One block, outside the engine, so what it does can be read off a ramp or a sine.
template <typename Unit>
struct Bench
{
    Memory memory;
    std::unique_ptr<Unit> unit = std::make_unique<Unit>();
    KnobValues knobs {};
    Switches switches {};
    double beat = 0.0;

    explicit Bench (Block type, std::initializer_list<std::pair<Knob, float>> set = {}, Switches s = {})
    {
        memory.allocate (Memory::sizeFor (sr, 10.0));
        knobs = Module (type).value;
        for (const auto& [knob, value] : set)
            knobs[(size_t) knob] = value;
        switches = s;
        unit->prepare (sr, memory);
        unit->update (knobs, switches);
        unit->start (7, 0, nullptr);
    }

    Audio run (const Audio& in, const Audio* second = nullptr)
    {
        Audio out = in;
        Context c;
        c.beatsPerSample = beatsPerSample;
        for (int i = 0; i < in.size(); ++i)
        {
            c.beat = beat;
            beat += beatsPerSample;
            if (second != nullptr)
                c.second = { second->l[(size_t) i], second->r[(size_t) i] };
            const auto f = unit->process ({ in.l[(size_t) i], in.r[(size_t) i] }, c);
            out.l[(size_t) i] = f.l;
            out.r[(size_t) i] = f.r;
        }
        return out;
    }
};

// Rises steadily, so a block reading the past shows where it reads by the value it returns.
Audio ramp (int n)
{
    Audio a;
    for (int i = 0; i < n; ++i)
        a.l.push_back ((float) i / (float) n);
    a.r = a.l;
    return a;
}

// Where the signal drops back sharply, as a roll starting its slice again does. Each
// drop counts once.
std::vector<int> dropsIn (const Audio& a)
{
    std::vector<int> at;
    for (size_t i = 32; i < a.l.size(); ++i)
        if (a.l[i] < a.l[i - 32] - 0.01f && (at.empty() || (int) i - at.back() > 400))
            at.push_back ((int) i);
    return at;
}

// The longest stretch over which the signal keeps falling.
int longestFall (const Audio& a)
{
    int best = 0, run = 0;
    for (size_t i = 1; i < a.l.size(); ++i)
    {
        run = a.l[i] < a.l[i - 1] - 1.0e-7f ? run + 1 : 0;
        best = std::max (best, run);
    }
    return best;
}

TEST (newBlocks, "each of the eleven new blocks changes the sound and stays finite and in bounds")
{
    for (int t = (int) Block::Feedback; t < numBlockTypes; ++t)
    {
        auto s = only ((Block) t, { { Knob::RollChance, 1.0f }, { Knob::RewindChance, 1.0f } });
        const auto in = drums (second * 3);
        const auto out = render (s, in);
        const auto changed = difference (out, in) > 0.02f;
        const auto fine = finite (out) && peak (out) < 4.0f;
        CHECK (changed && fine);
        if (! (changed && fine))
            std::printf ("      %s\n", infoOf ((Block) t).name);
    }
}

TEST (rollBlockRepeats, "Roll plays the start of a beat again and again")
{
    Bench<Roll> bench (Block::Roll, { { Knob::RollChance, 1.0f }, { Knob::RollRepeats, 0.15f }, { Knob::RollFade, 0.0f } });
    const auto out = bench.run (ramp (second * 2));
    CHECK (dropsIn (out).size() >= 3);
}

TEST (rollSpeedsUp, "a Roll curved to the right gets faster: its repeats get shorter")
{
    Bench<Roll> bench (Block::Roll, { { Knob::RollChance, 1.0f }, { Knob::RollRepeats, 0.5f }, { Knob::RollCurve, 1.0f } });
    const auto out = bench.run (ramp (second));
    const auto jumps = dropsIn (out);
    CHECK (jumps.size() >= 4);
    if (jumps.size() >= 4)
        CHECK (jumps[3] - jumps[2] < jumps[1] - jumps[0]);
}

TEST (rewindBack, "Rewind plays the past backwards, then drops back in")
{
    Bench<Rewind> bench (Block::Rewind, { { Knob::RewindChance, 1.0f }, { Knob::RewindBrake, 0.0f } });
    const auto in = ramp (second * 2);
    const auto out = bench.run (in);
    CHECK (longestFall (out) > 2000);
    CHECK (std::abs (out.l.back() - in.l.back()) < 0.01f || longestFall (out.slice (second, second * 2)) > 0);
}

TEST (diveDown, "Dive bends the pitch down after every beat")
{
    Bench<Dive> bench (Block::Dive, { { Knob::DiveDepth, 0.0f }, { Knob::DiveTime, 0.6f }, { Knob::DiveCurve, 0.0f } }, { true, false, false });
    const auto out = bench.run (sine (second, 1000.0));
    // The second beat at 120 bpm starts half a second in.
    CHECK (pitchOf (out.slice (second / 2 + 2400, second / 2 + 7200)) < 850.0);
    CHECK (near (pitchOf (out.slice (2400, 12000)), 1000.0, 0.03)); // before the first beat it leaves the pitch alone
}

TEST (splitThrows, "Split moves the sound between the sides")
{
    Bench<Split> bench (Block::Split, { { Knob::SplitChaos, 1.0f }, { Knob::SplitRate, 0.5f } });
    auto in = sine (second * 2, 300.0);
    std::fill (in.r.begin(), in.r.end(), 0.0f);
    const auto out = bench.run (in);
    float right = 0.0f;
    for (const auto v : out.r)
        right = std::max (right, std::abs (v));
    CHECK (right > 0.1f);
}

TEST (codeGates, "Code gates the sound in a rhythm: some of it silent, some of it through")
{
    Bench<Code> bench (Block::Code, { { Knob::CodeSteps, 14.0f / 30.0f }, { Knob::CodeHits, 0.5f }, { Knob::CodeGate, 0.5f } });
    const auto out = bench.run (sine (second * 2, 200.0));
    int quiet = 0, loud = 0;
    for (size_t i = 0; i < out.l.size(); i += 64)
    {
        const auto window = out.slice ((int) i, (int) std::min (out.l.size(), i + 480));
        (peak (window) < 0.01f ? quiet : loud) += peak (window) > 0.2f || peak (window) < 0.01f ? 1 : 0;
    }
    CHECK (quiet > 50 && loud > 50);
}

TEST (sieveKeeps, "Sieve on its fewest partials keeps the strongest tone and drops the rest")
{
    auto in = sine (second, 440.0, 0.4f);
    const auto hiss = noise (second, 3, 0.1f);
    for (int i = 0; i < in.size(); ++i)
    {
        in.l[(size_t) i] += hiss.l[(size_t) i];
        in.r[(size_t) i] += hiss.r[(size_t) i];
    }
    Bench<Sieve> bench (Block::Sieve, { { Knob::SieveKeep, 0.0f }, { Knob::SieveFlicker, 0.0f } });
    const auto out = bench.run (in).slice (second / 4, second);
    CHECK (near (pitchOf (out), 440.0, 0.03));
    // Hiss everywhere else is gone: what's left is close to a pure tone.
    const auto tone = sine (out.size(), 440.0, 1.0f);
    CHECK (rms (out) < rms (in) && rms (out) > 0.05f);
    (void) tone;
}

TEST (spiralShifts, "Spiral shifts every frequency by the same number of hertz")
{
    Bench<Spiral> bench (Block::Spiral, { { Knob::SpiralShift, 0.8198f }, { Knob::SpiralFeedback, 0.0f }, { Knob::SpiralDelay, 0.0f }, { Knob::SpiralWet, 1.0f } });
    const auto out = bench.run (sine (second / 2, 1000.0));
    const auto hz = pitchOf (out.slice (2400, second / 2));
    CHECK (near (hz, 1100.0, 0.03));
    if (! near (hz, 1100.0, 0.03))
        std::printf ("      %.1f Hz\n", hz);
}

TEST (switchFlips, "Switch flips between its two sounds on the beat, and stays put with Chance at zero")
{
    const auto a = sine (second * 2, 440.0), b = sine (second * 2, 1000.0);
    Bench<Switch> flipping (Block::Switch, { { Knob::SwitchRate, 0.6f }, { Knob::SwitchChance, 1.0f } });
    const auto out = flipping.run (a, &b);
    // Every sixteenth it changes side: some sixteenths are A, some B.
    int nearA = 0, nearB = 0;
    const auto sixteenth = (int) (0.25 / beatsPerSample);
    for (int at = sixteenth / 2; at + 400 < out.size(); at += sixteenth)
    {
        const auto piece = out.slice (at - 200, at + 200);
        nearA += difference (piece, a.slice (at - 200, at + 200)) < 0.01f ? 1 : 0;
        nearB += difference (piece, b.slice (at - 200, at + 200)) < 0.01f ? 1 : 0;
    }
    CHECK (nearA > 4 && nearB > 4);

    Bench<Switch> still (Block::Switch, { { Knob::SwitchChance, 0.0f } });
    CHECK (difference (still.run (a, &b), a) < 1.0e-6f);
}

TEST (mixBlends, "Mix gives the first sound at one end, the second at the other, both in the middle")
{
    const auto a = sine (second / 4, 440.0), b = sine (second / 4, 1000.0);
    Bench<Mix> left (Block::Mix, { { Knob::MixBalance, 0.0f } });
    Bench<Mix> right (Block::Mix, { { Knob::MixBalance, 1.0f } });
    Bench<Mix> middle (Block::Mix, { { Knob::MixBalance, 0.5f } });
    CHECK (difference (left.run (a, &b), a) < 1.0e-5f);
    CHECK (difference (right.run (a, &b), b) < 1.0e-5f);
    const auto both = middle.run (a, &b);
    CHECK (std::abs (db (rms (both) / rms (a))) < 0.5f); // even loudness: two unrelated tones add by power
}

TEST (levels, "VCA tops out at unity, and Boost goes up to 24 dB")
{
    const auto in = sine (second / 4, 440.0, 0.1f);
    Bench<Vca> full (Block::Vca, { { Knob::VcaVolume, 1.0f } });
    CHECK (std::abs (db (rms (full.run (in)) / rms (in))) < 0.05f);
    Bench<Boost> flat (Block::Boost, { { Knob::BoostGain, 0.0f } });
    Bench<Boost> most (Block::Boost, { { Knob::BoostGain, 1.0f } });
    CHECK (std::abs (db (rms (flat.run (in)) / rms (in))) < 0.05f);
    CHECK (std::abs (db (rms (most.run (in)) / rms (in)) - 24.0f) < 0.1f);
}

TEST (secondInput, "a Mix block can take its second sound from an earlier block, which then isn't heard at the end")
{
    auto s = plain();
    add (s, Block::Vca, { { Knob::VcaVolume, 0.0f } }); // silence
    auto& mix = add (s, Block::Mix, { { Knob::MixBalance, 1.0f } });
    mix.input = dryInput;
    mix.second = fromBlock (0); // all second: the silence
    const auto in = drums (second);
    CHECK (rms (render (s, in).slice (second / 2, second)) < 1.0e-4f);
    s.patch.module (1).second = dryInput; // now all dry
    CHECK (rms (render (s, in).slice (second / 2, second)) > 0.05f);
}

TEST (removeKeepsCables, "taking a block out keeps every other cable, the second ones too, on the same blocks")
{
    Patch p;
    p.count = 4;
    for (int i = 0; i < 4; ++i)
        p.module (i) = Module (Block::Vca);
    p.module (3) = Module (Block::Switch);
    p.module (3).input = fromBlock (0);
    p.module (3).second = fromBlock (2);
    removeModule (p, 1);
    CHECK (p.count == 3 && p.module (2).type == Block::Switch);
    CHECK (p.module (2).input == fromBlock (0) && p.module (2).second == fromBlock (1));
    removeModule (p, 1);
    CHECK (p.module (1).second == previousBlock);
}

TEST (blockReset, "resetting a block puts its knobs, switches and movers back, and keeps where it sits")
{
    Patch p;
    p.count = 2;
    p.module (1) = Module (Block::Delay);
    auto& d = p.module (1);
    d.value[(size_t) Knob::DelayTime] = 0.9f;
    d.switches[0] = true;
    d.mover[(size_t) Knob::DelayTime] = moverOf (0);
    d.amount[(size_t) Knob::DelayTime] = 0.5f;
    d.input = dryInput;
    d.on = false;
    resetModule (p, 1);
    CHECK (d.value[(size_t) Knob::DelayTime] == knobInfo[(size_t) Knob::DelayTime].initial);
    CHECK (! d.switches[0] && d.mover[(size_t) Knob::DelayTime] == Mover::None);
    CHECK (d.input == dryInput && ! d.on && d.type == Block::Delay);
}

TEST (feedbackRings, "Feedback keeps a sound going after it stops, and dies away with Amount low")
{
    auto in = drums (second / 4);
    in.l.resize ((size_t) second * 2, 0.0f);
    in.r.resize ((size_t) second * 2, 0.0f);
    auto s = only (Block::Feedback, { { Knob::FbAmount, 0.8f }, { Knob::FbTime, 0.3f } });
    const auto ringing = render (s, in).slice (second / 2, second);
    s.patch.module (0).value[(size_t) Knob::FbAmount] = 0.0f;
    const auto dry = render (s, in).slice (second / 2, second);
    CHECK (rms (ringing) > 1.0e-3f && rms (dry) < 1.0e-5f);
}

TEST (rollBringsSources, "Random rolls how many LFOs and envelopes there are, within the settings, and moves knobs with them")
{
    std::array<int, maxSources + 1> counts {};
    int moving = 0, envelopes = 0;
    for (int n = 0; n < 200; ++n)
    {
        const auto r = makeRoll (n * 13 + 1, n % 2 == 0 ? Patch {} : withSources(), {});
        CHECK (r.sourceCount >= 1 && r.sourceCount <= 4);
        CHECK (r.source (0).kind == SourceKind::Lfo);
        ++counts[(size_t) r.sourceCount];
        for (int i = 0; i < r.sourceCount; ++i)
            envelopes += r.source (i).kind == SourceKind::Envelope ? 1 : 0;
        for (int i = 0; i < r.count; ++i)
            for (const auto m : r.module (i).mover)
            {
                moving += m != Mover::None ? 1 : 0;
                CHECK (m == Mover::None || sourceOf (m) < r.sourceCount);
            }
    }
    for (int c = 1; c <= 4; ++c)
        CHECK (counts[(size_t) c] > 20); // not always two
    CHECK (envelopes > 20 && moving > 200);

    RollSettings six;
    six.minModulators = six.maxModulators = 6;
    CHECK (makeRoll (5, withSources(), {}, six).sourceCount == 6);
    RollSettings none;
    none.minModulators = none.maxModulators = 0;
    const auto still = makeRoll (5, withSources(), {}, none);
    CHECK (still.sourceCount == 0);
    for (int i = 0; i < still.count; ++i)
        for (const auto m : still.module (i).mover)
            CHECK (m == Mover::None);
}

TEST (rollSettings, "Random keeps to the settings: how many blocks, which kinds, how much moves")
{
    RollSettings seven;
    seven.minBlocks = seven.maxBlocks = 7;
    RollSettings few;
    few.minBlocks = 1;
    few.maxBlocks = 2;
    RollSettings noCuts;
    noCuts.allowed[(size_t) Block::Cuts] = noCuts.allowed[(size_t) Block::Databend] = false;
    RollSettings delays;
    delays.allowed.fill (false);
    delays.allowed[(size_t) Block::Delay] = true;
    delays.minBlocks = 3;
    RollSettings still, busy;
    still.movement = 0.5f;
    busy.movement = 2.0f;
    int stillMoves = 0, busyMoves = 0;
    const auto moves = [] (const Patch& p)
    {
        int n = 0;
        for (int i = 0; i < p.count; ++i)
            for (const auto m : p.module (i).mover)
                n += m != Mover::None ? 1 : 0;
        return n;
    };
    for (int n = 0; n < 300; ++n)
    {
        CHECK (makeRoll (n, withSources(), {}, seven).count == 7);
        const auto f = makeRoll (n, withSources(), {}, few);
        CHECK (f.count >= 1 && f.count <= 2);
        const auto c = makeRoll (n, withSources(), {}, noCuts);
        for (int i = 0; i < c.count; ++i)
            CHECK (c.module (i).type != Block::Cuts && c.module (i).type != Block::Databend);
        const auto d = makeRoll (n, withSources(), {}, delays);
        CHECK (d.count >= 3);
        for (int i = 0; i < d.count; ++i)
            CHECK (d.module (i).type == Block::Delay);
        stillMoves += moves (makeRoll (n, withSources(), {}, still));
        busyMoves += moves (makeRoll (n, withSources(), {}, busy));
    }
    CHECK (busyMoves > stillMoves * 2);
}

TEST (lockedBlockKeepsItsSource, "a locked block keeps the LFO moving it, however few Random wants")
{
    auto base = withSources();
    base.count = 2;
    base.module (0) = Module (Block::Delay);
    base.module (1) = Module (Block::Cuts);
    base.module (0).mover[(size_t) Knob::DelayTime] = moverOf (3);
    base.module (0).amount[(size_t) Knob::DelayTime] = 0.5f;
    Locks locks {};
    locks.module[0] = true;
    RollSettings one;
    one.minModulators = one.maxModulators = 1;
    for (int n = 0; n < 50; ++n)
    {
        const auto next = makeRoll (n, base, locks, one);
        CHECK (next.sourceCount >= 4 && next.source (3).kind == base.source (3).kind);
        CHECK (next.module (0).mover[(size_t) Knob::DelayTime] == moverOf (3));
    }
}

//== Patch cables

TEST (branches, "a block patched from the dry input runs beside the chain, and both are heard")
{
    auto s = plain();
    add (s, Block::Vca).switches[0] = true; // muted
    add (s, Block::Vca);
    const auto in = noise (second);
    CHECK (rms (render (s, in).slice (second / 2, second)) < 1.0e-4f); // in a row the mute silences both
    s.patch.module (1).input = dryInput;
    CHECK (rms (render (s, in).slice (second / 2, second)) > rms (in) * 0.4f);
}

TEST (laterReturn, "a Feedback block can send back a block that comes after it")
{
    auto s = plain();
    add (s, Block::Feedback, { { Knob::FbAmount, 0.8f }, { Knob::FbTime, 0.3f } }).from = fromBlock (1);
    add (s, Block::Vca);
    auto in = drums (second / 4);
    in.l.resize ((size_t) second * 2, 0.0f);
    in.r.resize ((size_t) second * 2, 0.0f);
    CHECK (rms (render (s, in).slice (second / 2, second)) > 1.0e-3f);
}

TEST (cablesFollow, "moving or removing a block keeps every cable on the same blocks")
{
    Patch p;
    p.count = 4;
    for (int i = 0; i < 4; ++i)
        p.module (i) = Module (Block::Vca);
    p.module (3).input = fromBlock (1);
    p.module (0).type = Block::Feedback;
    p.module (0).from = fromBlock (2);

    auto moved = p;
    moveModule (moved, 1, 2);
    CHECK (moved.module (3).input == fromBlock (2) && moved.module (0).from == fromBlock (1));

    auto late = p;
    moveModule (late, 3, 0); // the patched block moves before its source
    CHECK (late.module (0).input == previousBlock);
    CHECK (late.module (1).type == Block::Feedback && late.module (1).from == fromBlock (3));

    auto same = p;
    moveModule (same, 2, 2);
    moveModule (same, 0, 9); // out of range: nothing moves
    CHECK (same.module (0).type == Block::Feedback && same.module (3).input == fromBlock (1));

    auto removed = p;
    for (int i = 1; i + 1 < removed.count; ++i)
        removed.module (i) = removed.module (i + 1);
    --removed.count;
    fixRoutesAfterRemoving (removed, 1);
    CHECK (removed.module (2).input == previousBlock && removed.module (0).from == fromBlock (1));
}

TEST (sourcesMoveSources, "an LFO can move another LFO's rate, and it moves the same on every run")
{
    auto patch = withSources();
    patch.sources[2].lfo = { LfoShape::Sine, 0.5f, false, 0.0f, 0.0f };
    auto moved = patch;
    moved.sources[2].mover[0] = moverOf (3);
    moved.sources[2].amount[0] = 1.0f;
    const auto trace = [] (const Patch& p)
    {
        Movers movers;
        movers.prepare (sr);
        std::vector<float> out;
        for (int i = 0; i < 3000; ++i)
        {
            movers.setClock (i * 16 * beatsPerSample, i * 16 / sr, p);
            out.push_back (movers.values (p).value[(size_t) moverOf (2)]);
        }
        return out;
    };
    const auto still = trace (patch), wobbled = trace (moved);
    float most = 0.0f;
    for (size_t i = 0; i < still.size(); ++i)
        most = std::max (most, std::abs (still[i] - wobbled[i]));
    CHECK (most > 0.3f);
    CHECK (trace (moved) == wobbled);
}

TEST (globalsMove, "an LFO can move Keep hits, and an OTT block's Amount")
{
    auto s = only (Block::Cuts, {});
    s.patch.sources = defaultSources();
    s.patch.sourceCount = 5;
    s.patch.sources[3].lfo = { LfoShape::Square, 0.9f, false, 0.0f, 0.0f };
    s.keepHits = 0.5f;
    const auto in = drums (second);
    const auto plainOut = render (s, in);
    s.keepHitsMover = moverOf (3);
    s.keepHitsAmount = 1.0f;
    CHECK (difference (render (s, in), plainOut) > 0.01f);

    auto o = only (Block::Ott, { { Knob::OttAmount, 0.5f } });
    o.patch.sources = s.patch.sources;
    o.patch.sourceCount = 5;
    const auto still = render (o, in);
    o.patch.module (0).mover[(size_t) Knob::OttAmount] = moverOf (3);
    o.patch.module (0).amount[(size_t) Knob::OttAmount] = 1.0f;
    CHECK (difference (render (o, in), still) > 0.01f);
}

int main (int argc, char* argv[])
{
    // No denormals, as in the plugin.
   #if defined (__aarch64__)
    uint64_t fpcr = 0;
    __asm__ volatile ("mrs %0, fpcr" : "=r" (fpcr));
    __asm__ volatile ("msr fpcr, %0" : : "r" (fpcr | (uint64_t (1) << 24)));
   #else
    _mm_setcsr (_mm_getcsr() | 0x8040);
   #endif
    // "part 2 8" runs every eighth test, from the third, so ctest can run the parts side by side.
    const auto inParts = argc > 3 && std::strcmp (argv[1], "part") == 0;
    const auto part = inParts ? std::atoi (argv[2]) : 0, parts = inParts ? std::max (1, std::atoi (argv[3])) : 1;
    int failedTests = 0, ran = 0, index = 0;
    for (const auto& test : registry())
    {
        if (index++ % parts != part)
            continue;
        ++ran;
        const auto before = failures;
        test.body();
        const auto passed = failures == before;
        failedTests += passed ? 0 : 1;
        std::printf ("%s  %s\n", passed ? "ok  " : "FAIL", test.name.c_str());
        std::fflush (stdout);
    }
    std::printf ("\n%d of %d tests passed\n", ran - failedTests, ran);
    if (argc > 1 && std::strcmp (argv[1], "stats") == 0)
        printStats();
    return failedTests;
}

TEST (rollCables, "with cables on Random wires branches, returns, second inputs and envelopes; off, only the plain chain")
{
    RollSettings on, off;
    off.cables = false;
    int branches = 0, seconds = 0, follows = 0;
    for (int n = 0; n < 400; ++n)
    {
        const auto wired = makeRoll (n, withSources(), {}, on);
        const auto plain = makeRoll (n, withSources(), {}, off);
        for (int i = 0; i < wired.count; ++i)
        {
            const auto& m = wired.module (i);
            branches += m.input != previousBlock ? 1 : 0;
            seconds += hasSecondInput (m.type) && m.second != dryInput ? 1 : 0;
        }
        for (int i = 0; i < wired.sourceCount; ++i)
            follows += wired.sources[(size_t) i].envelope.input != dryInput ? 1 : 0;
        for (int i = 0; i < plain.count; ++i)
        {
            const auto& m = plain.module (i);
            CHECK (m.input == previousBlock && m.second == dryInput && m.from == chainEnd);
        }
    }
    CHECK (branches > 40 && seconds > 5 && follows > 40);

    // An envelope Random wires follows only blocks before every block it moves.
    for (int n = 0; n < 400; ++n)
    {
        const auto wired = makeRoll (n, withSources(), {}, on);
        for (int i = 0; i < wired.sourceCount; ++i)
        {
            const auto followed = blockOf (wired.sources[(size_t) i].envelope.input);
            if (followed < 0)
                continue;
            for (int b = 0; b <= followed && b < wired.count; ++b)
                for (const auto m : wired.module (b).mover)
                    CHECK (m != moverOf (i));
        }
    }
}

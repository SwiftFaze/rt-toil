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
#include <immintrin.h>
#include <memory>
#include <new>
#include <string>
#include <vector>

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

// Nothing switched on, no OTT: the plugin should be a wire.
Settings plain()
{
    Settings s;
    s.patch.on.fill (false);
    s.ott = 0.0f;
    return s;
}

Settings only (Block block, std::initializer_list<std::pair<Knob, float>> knobs)
{
    auto s = plain();
    s.patch.on[(size_t) block] = true;
    for (const auto& [knob, value] : knobs)
        s.patch.value[(size_t) knob] = value;
    return s;
}

Settings rolled (int number)
{
    Settings s;
    s.patch = makeRoll (number, {}, 1.0f, {});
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
        s.ott = 1.0f;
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

TEST (orders, "all 120 block orders survive being saved as a number")
{
    for (int i = 0; i < numOrders; ++i)
    {
        auto order = orderFromIndex (i);
        CHECK (indexFromOrder (order) == i);
        std::sort (order.begin(), order.end());
        CHECK (order == Patch().order);
    }
}

TEST (orderMatters, "changing the order changes the sound")
{
    auto s = only (Block::Databend, { { Knob::BendDamage, 1.0f } });
    s.patch.on[(size_t) Block::Metal] = true;
    const auto in = drums (second * 2);
    const auto a = render (s, in);
    std::reverse (s.patch.order.begin(), s.patch.order.end());
    CHECK (difference (a, render (s, in)) > 0.1f);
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
    s.patch.sync = true;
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

//== What every sound has to obey

TEST (rollsBehave, "400 rolls stay finite and under the limiter, with OTT flat out")
{
    for (int n = 0; n < 400; ++n)
    {
        auto s = rolled (n * 25);
        s.ott = 1.0f;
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
    s.patch.on.fill (true);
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
        rig->settings.patch = makeRoll (n * 99, rig->settings.patch, n % 3 == 0 ? 0.4f : 1.0f, {});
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
        s.patch.on.fill (true);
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
            std::printf ("    roll %d matched %.3f\n", n, match);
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

TEST (rollRepeats, "a catalogue number is always the same sound")
{
    for (int n = 0; n < 200; ++n)
        CHECK (sameSound (makeRoll (n, {}, 1.0f, {}), makeRoll (n, rolled (n + 1).patch, 1.0f, {})));
}

TEST (locks, "a locked block is never touched")
{
    for (int n = 0; n < 200; ++n)
    {
        const auto base = rolled (n + 500).patch;
        Locks locks {};
        locks.block[(size_t) Block::Grains] = true;
        const auto next = makeRoll (n, base, 1.0f, locks);
        CHECK (next.isOn (Block::Grains) == base.isOn (Block::Grains));
        for (auto k = (size_t) Knob::GrainSize; k <= (size_t) Knob::GrainStretch; ++k)
            CHECK (next.value[k] == base.value[k] && next.mover[k] == base.mover[k] && next.amount[k] == base.amount[k]);
    }
}

TEST (blockDice, "a block's own dice change that block and nothing else")
{
    for (int n = 0; n < 200; ++n)
    {
        const auto base = rolled (n + 500).patch;
        const auto next = rollBlock (n, base, 1.0f, Block::Metal);
        CHECK (next.isOn (Block::Metal));
        CHECK (next.order == base.order);
        for (size_t k = 0; k < (size_t) Knob::MetalNote; ++k)
            CHECK (next.value[k] == base.value[k]);
    }
}

TEST (range, "Range sets how far a roll goes from where you are")
{
    const auto distance = [] (float range)
    {
        double sum = 0.0;
        for (int n = 0; n < 300; ++n)
        {
            const auto base = rolled (n + 5000).patch;
            const auto next = makeRoll (n, base, range, {});
            for (size_t k = 0; k < next.value.size(); ++k)
                sum += std::abs (next.value[k] - base.value[k]);
        }
        return sum;
    };
    const auto small = distance (0.15f), medium = distance (0.5f), full = distance (1.0f);
    CHECK (small > 0.0);
    CHECK (medium > small * 2.0);
    CHECK (full > medium * 1.5);
}

TEST (mostRollsWork, "nearly every roll is audible and clearly different from the input")
{
    RollTester tester;
    tester.prepare (sr);
    int good = 0;
    constexpr int tried = 400;
    for (int i = 0; i < tried; ++i)
        good += tester.test (makeRoll (i * 25 + 3, {}, 1.0f, {})).good() ? 1 : 0;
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
    silent.on.fill (false);
    silent.number = 9;
    rig.settings.patch = silent;
    rig.engine.roll (silent, Morph::Cut, 0.0f);
    const auto out = rig.play (in);
    CHECK (difference (out.slice (1000, second), in.slice (1000, second)) < 1.0e-4f);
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
        Patch patch;
        for (auto& lfo : patch.lfo)
            lfo.shape = (LfoShape) shape;
        patch.lfo[2].smooth = 0.6f;
        for (int m = 1; m < numMovers; ++m)
        {
            const auto mover = (Mover) m;
            const auto span = knobSpan (0.4f, mover, 0.5f);
            float low = 1.0f, high = 0.0f;
            movers.reset();
            for (int i = 0; i < 60000; ++i)
            {
                for (int j = 0; j < 16; ++j)
                    movers.listen ({ i % 3000 < 300 ? 0.5f : 0.0f, 0.0f }, patch.envelope);
                movers.setClock (i * 16 * beatsPerSample, i * 16 / sr);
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

TEST (lfoLocks, "Random leaves locked LFOs alone, and an LFO's dice change only that LFO")
{
    for (int n = 0; n < 200; ++n)
    {
        const auto base = rolled (n + 700).patch;
        Locks locks {};
        locks.lfo[1] = locks.lfo[numLfos] = true;
        const auto next = makeRoll (n, base, 1.0f, locks);
        CHECK (next.lfo[1] == base.lfo[1] && next.envelope == base.envelope);

        const auto diced = rollLfo (n, base, 1.0f, 2);
        for (int i = 0; i < numLfos; ++i)
            if (i != 2)
                CHECK (diced.lfo[(size_t) i] == base.lfo[(size_t) i]);
        CHECK (diced.value == base.value && diced.on == base.on && diced.envelope == base.envelope);
    }
    int changed = 0;
    for (int n = 0; n < 100; ++n)
        changed += makeRoll (n, {}, 1.0f, {}).lfo[0] != makeRoll (n + 1, {}, 1.0f, {}).lfo[0] ? 1 : 0;
    CHECK (changed > 90);
}

TEST (switchedOff, "a switched-off LFO or envelope leaves its knobs where they are set, and Random keeps the switch")
{
    Movers movers;
    movers.prepare (sr);
    Patch patch;
    for (auto& lfo : patch.lfo)
        lfo.on = false;
    patch.envelope.on = false;
    for (int i = 0; i < 4000; ++i)
    {
        movers.listen ({ i % 400 < 40 ? 0.8f : 0.0f, 0.0f }, patch.envelope);
        movers.setClock (i * 37 * beatsPerSample, i * 37 / sr);
        for (int m = 1; m < numMovers; ++m)
            CHECK (movedValue (0.3f, (Mover) m, 1.0f, movers.values (patch)) == 0.3f);
    }
    for (int n = 0; n < 50; ++n)
    {
        const auto next = makeRoll (n, patch, 1.0f, {});
        CHECK (! next.envelope.on);
        for (const auto& lfo : next.lfo)
            CHECK (! lfo.on);
        CHECK (rollLfo (n, patch, 1.0f, 0).lfo[0].on == false);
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
        Patch patch;
        patch.envelope.threshold = threshold;
        patch.envelope.release = 0.0f; // 20 ms, so it has let go well before the next hit
        float quietest = 1.0f, loudest = 0.0f;
        for (int i = 0; i < second * 2; ++i)
        {
            movers.listen ({ level (i), 0.0f }, patch.envelope);
            const auto v = movers.values (patch)[(size_t) Mover::Envelope];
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
    Metal metal;
    metal.prepare (sr);
    KnobValues knobs = Patch().value;
    knobs[(size_t) Knob::MetalWet] = 0.0f;
    knobs[(size_t) Knob::MetalFm] = 0.6f;
    metal.update (knobs);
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
    s.mixMover = Mover::Lfo4;
    s.mixAmount = 1.0f;
    s.patch.lfo[3] = { LfoShape::Square, 0.0f, true, 0.0f, 0.0f }; // four bars, 8 s: wet for 4 s, then dry
    const auto in = sine (second * 8, 220.0);
    const auto out = Rig (s).play (in, 256, 0.0);
    const auto wet = difference (out.slice (second, second * 3), in.slice (second, second * 3));
    const auto dry = difference (out.slice (second * 5, second * 7), in.slice (second * 5, second * 7));
    CHECK (dry < 1.0e-6f);
    CHECK (wet > 0.1f);
}

TEST (activity, "the display sees which block is acting, and where a new sound starts")
{
    const auto busiest = [] (Rig& rig)
    {
        rig.play (drums (second * 2));
        BlockActivity most {};
        for (int age = 0; age < 100; ++age)
            for (size_t b = 0; b < most.size(); ++b)
                most[b] = std::max (most[b], rig.engine.scope().at (age).acting[b]);
        return most;
    };
    Rig dry (plain());
    for (const auto a : busiest (dry))
        CHECK (a == 0.0f);

    Rig cuts (only (Block::Cuts, { { Knob::CutSilence, 0.8f }, { Knob::CutStutter, 0.8f } }));
    const auto acting = busiest (cuts);
    CHECK (acting[(size_t) Block::Cuts] > 0.5f);
    CHECK (acting[(size_t) Block::Metal] == 0.0f);

    Rig metal (only (Block::Metal, {}));
    CHECK (busiest (metal)[(size_t) Block::Metal] > 0.3f);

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
        auto s = plain();
        s.ott = amount;
        const auto out = render (s, source).slice (second, second * 4);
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
        const auto v = tester.test (makeRoll (i * 5, {}, 1.0f, {}));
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
        tester.test (makeRoll (i, {}, 1.0f, {}));
    std::printf ("testing a roll takes %.0f ms\n",
                 std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() * 20.0);
}

} // namespace

int main (int argc, char* argv[])
{
    _mm_setcsr (_mm_getcsr() | 0x8040); // no denormals, as in the plugin
    int failedTests = 0;
    for (const auto& test : registry())
    {
        const auto before = failures;
        test.body();
        const auto passed = failures == before;
        failedTests += passed ? 0 : 1;
        std::printf ("%s  %s\n", passed ? "ok  " : "FAIL", test.name.c_str());
        std::fflush (stdout);
    }
    std::printf ("\n%d of %d tests passed\n", (int) registry().size() - failedTests, (int) registry().size());
    if (argc > 1 && std::strcmp (argv[1], "stats") == 0)
        printStats();
    return failedTests;
}

// Tests for the DSP core. No framework: each TEST registers itself, CHECK records a
// failure and carries on, and the exit code is the number of failed tests.

#include "dsp/GlitchEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <string>
#include <vector>

using namespace skitter;

//== Allocation counter, to prove process() never touches the heap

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
constexpr int stepSamples = 6000; // a 1/16 note at 120 bpm and 48 kHz

struct Audio
{
    std::vector<float> l, r;
    int size() const { return (int) l.size(); }
};

Audio noise (int n, uint64_t seed = 5)
{
    Rng rng (seed);
    Audio a;
    for (int i = 0; i < n; ++i)
    {
        a.l.push_back (rng.bipolar() * 0.5f);
        a.r.push_back (rng.bipolar() * 0.5f);
    }
    return a;
}

// Every sample differs from its neighbours, so an output sample identifies its source.
Audio ramp (int n)
{
    Audio a;
    for (int i = 0; i < n; ++i)
        a.l.push_back ((float) i / (float) n);
    a.r = a.l;
    return a;
}

Audio sine (int n, double hz, float level = 0.5f)
{
    Audio a;
    for (int i = 0; i < n; ++i)
        a.l.push_back (level * (float) std::sin (6.283185307179586 * hz * i / sr));
    a.r = a.l;
    return a;
}

EngineParams plain()
{
    EngineParams p;
    p.smoothMs = 0.0f;
    return p;
}

void run (GlitchEngine& e, Audio& a, const EngineParams& p, int block = 256, double startPpq = 0.0)
{
    for (int pos = 0; pos < a.size(); pos += block)
    {
        const auto n = std::min (block, a.size() - pos);
        e.process (a.l.data() + pos, a.r.data() + pos, n, p,
                   { startPpq + pos * bpm / (60.0 * sr), bpm, true });
    }
}

Audio render (Audio a, const EngineParams& p, int block = 256, double startPpq = 0.0)
{
    GlitchEngine e;
    e.prepare (sr);
    run (e, a, p, block, startPpq);
    return a;
}

float peak (const Audio& a, int from = 0, int to = -1)
{
    float m = 0.0f;
    for (int i = from; i < (to < 0 ? a.size() : to); ++i)
        m = std::max ({ m, std::abs (a.l[(size_t) i]), std::abs (a.r[(size_t) i]) });
    return m;
}

float rms (const std::vector<float>& v, int from, int to)
{
    double sum = 0.0;
    for (int i = from; i < to; ++i)
        sum += (double) v[(size_t) i] * v[(size_t) i];
    return (float) std::sqrt (sum / (to - from));
}

bool finite (const Audio& a)
{
    const auto ok = [] (float v) { return std::isfinite (v); };
    return std::all_of (a.l.begin(), a.l.end(), ok) && std::all_of (a.r.begin(), a.r.end(), ok);
}

float maxDifference (const Audio& a, const Audio& b)
{
    float m = 0.0f;
    for (size_t i = 0; i < a.l.size(); ++i)
        m = std::max ({ m, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
    return m;
}

EngineParams everything (uint64_t seed)
{
    Rng rng (seed);
    EngineParams p;
    for (auto& s : p.steps)
        s = { (Fx) rng.range (0, numFx - 1), rng.uniform(), rng.uniform(), rng.uniform() };
    p.length = rng.range (1, 16);
    p.stepBeats = 0.125 * rng.range (1, 8);
    p.swing = rng.uniform();
    p.chaos = rng.uniform();
    p.evolve = rng.uniform();
    p.smoothMs = rng.uniform() * 20.0f;
    p.feedback = rng.uniform() * 0.95f;
    p.drive = rng.uniform();
    p.seed = (uint32_t) rng.next();
    return p;
}

//== Tests

TEST (passthrough, "an empty pattern passes audio through bit for bit")
{
    const auto in = noise (48000);
    CHECK (maxDifference (render (in, plain()), in) == 0.0f);
}

TEST (mixZero, "mix at zero is dry even when every step glitches")
{
    auto p = plain();
    p.mix = 0.0f;
    for (auto& s : p.steps)
        s.fx = Fx::Databend;
    const auto in = noise (48000);
    CHECK (maxDifference (render (in, p), in) == 0.0f);
}

TEST (stutter, "stutter repeats the first slice of the step exactly")
{
    auto p = plain();
    p.steps[1] = { Fx::Stutter, 2.0f / 11.0f, 0.5f, 1.0f }; // four slices
    const auto in = ramp (stepSamples * 3);
    const auto out = render (in, p);
    const int slice = stepSamples / 4;
    for (int i = 0; i < stepSamples; ++i)
        CHECK (out.l[(size_t) (stepSamples + i)] == in.l[(size_t) (stepSamples + i % slice)]);
    CHECK (out.l[(size_t) stepSamples - 1] == in.l[(size_t) stepSamples - 1]);
    CHECK (out.l[(size_t) stepSamples * 2] == in.l[(size_t) stepSamples * 2]);
}

TEST (reverse, "reverse plays the audio before the step backwards")
{
    auto p = plain();
    p.steps[2] = { Fx::Reverse, 0.5f, 0.0f, 1.0f };
    const auto in = ramp (stepSamples * 4);
    const auto out = render (in, p);
    for (int i = 0; i < stepSamples; i += 7)
        CHECK (out.l[(size_t) (stepSamples * 2 + i)] == in.l[(size_t) (stepSamples * 2 - 1 - i)]);
}

TEST (tapeStops, "tape stop falls in pitch and ends in silence")
{
    auto p = plain();
    p.steps[1] = { Fx::Tape, 0.5f, 0.25f, 1.0f };
    const auto out = render (sine (stepSamples * 3, 1000.0), p);
    const auto crossings = [&] (int from, int to)
    {
        int n = 0;
        for (int i = from + 1; i < to; ++i)
            n += (out.l[(size_t) i] >= 0) != (out.l[(size_t) i - 1] >= 0);
        return n;
    };
    CHECK (crossings (stepSamples, stepSamples + 1000) > crossings (stepSamples + 1500, stepSamples + 2500) * 3 / 2);
    CHECK (peak (out, stepSamples * 2 - 500, stepSamples * 2) < 1.0e-4f);
}

TEST (gate, "a closed gate is silent and only affects its own step")
{
    auto p = plain();
    p.steps[1] = { Fx::Gate, 0.0f, 0.0f, 1.0f };
    const auto out = render (noise (stepSamples * 3), p);
    CHECK (peak (out, 0, stepSamples) > 0.4f);
    CHECK (peak (out, stepSamples, stepSamples * 2) == 0.0f);
    CHECK (peak (out, stepSamples * 2) > 0.4f);
}

TEST (freezeLevel, "freeze sustains at roughly the level of what it grabbed")
{
    auto p = plain();
    p.steps[4] = { Fx::Freeze, 0.5f, 0.0f, 1.0f };
    const auto in = noise (stepSamples * 6);
    const auto out = render (in, p);
    const auto before = rms (in.l, 0, stepSamples * 4);
    const auto first = rms (out.l, stepSamples * 4, stepSamples * 4 + 2000);
    const auto whole = rms (out.l, stepSamples * 4, stepSamples * 5);
    CHECK (whole > before * 0.6f && whole < before * 1.6f);
    CHECK (first > before * 0.5f); // full level at once, no fade-in
}

TEST (freezePitch, "freeze keeps the pitch, and shift moves it by octaves")
{
    for (const auto [shift, expected] : { std::pair { 0.5f, 1000.0 }, std::pair { 0.75f, 2000.0 } })
    {
        auto p = plain();
        p.steps[8] = { Fx::Freeze, shift, 0.9f, 1.0f };
        const auto out = render (sine (stepSamples * 9, 1000.0), p);
        double best = 0.0, bestHz = 0.0;
        for (double hz = 100.0; hz < 6000.0; hz += 10.0)
        {
            double re = 0.0, im = 0.0;
            for (int i = stepSamples * 8; i < stepSamples * 9; ++i)
            {
                re += out.l[(size_t) i] * std::cos (6.283185307179586 * hz * i / sr);
                im += out.l[(size_t) i] * std::sin (6.283185307179586 * hz * i / sr);
            }
            if (re * re + im * im > best)
            {
                best = re * re + im * im;
                bestHz = hz;
            }
        }
        CHECK (std::abs (bestHz - expected) < 60.0);
    }
}

TEST (resonatePitch, "resonate rings at the chosen note")
{
    auto p = plain();
    p.steps[0] = { Fx::Resonate, 43.0f / 60.0f, 1.0f, 1.0f }; // MIDI note 69, 440 Hz
    Audio in;
    in.l.assign ((size_t) stepSamples, 0.0f);
    in.l[0] = 1.0f;
    in.r = in.l;
    const auto out = render (in, p);
    double bestSum = 0.0;
    int bestLag = 0;
    for (int lag = 60; lag < 170; ++lag)
    {
        double sum = 0.0;
        for (int i = 1000; i < 5000; ++i)
            sum += (double) out.l[(size_t) i] * out.l[(size_t) (i + lag)];
        if (sum > bestSum)
        {
            bestSum = sum;
            bestLag = lag;
        }
    }
    CHECK (std::abs (bestLag - sr / 440.0) < 2.0);
}

TEST (everyEffectDoesSomething, "every effect changes the sound at its default settings")
{
    for (int f = firstAudibleFx; f < numFx; ++f)
    {
        auto p = plain();
        p.steps[4] = { (Fx) f, 0.5f, 0.5f, 1.0f };
        const auto in = noise (stepSamples * 6);
        const auto out = render (in, p);
        float diff = 0.0f;
        for (int i = stepSamples * 4; i < stepSamples * 5; ++i)
            diff = std::max (diff, std::abs (out.l[(size_t) i] - in.l[(size_t) i]));
        if (diff < 0.05f)
            std::printf ("    %s changed nothing\n", fxInfo[(size_t) f].name);
        CHECK (diff >= 0.05f);
    }
}

TEST (bounded, "300 random patches stay finite and never blow up")
{
    for (uint64_t seed = 0; seed < 300; ++seed)
    {
        const auto out = render (noise (48000 * 2, seed), everything (seed));
        const auto ok = finite (out) && peak (out) < 4.0f;
        if (! ok)
            std::printf ("    seed %d peaked at %f\n", (int) seed, peak (out));
        CHECK (ok);
    }
}

TEST (feedbackSettles, "maximum feedback does not build up over a minute")
{
    for (int f = firstAudibleFx; f < numFx; ++f)
    {
        auto p = plain();
        p.feedback = 0.95f;
        for (auto& s : p.steps)
            s = { (Fx) f, 0.5f, 0.6f, 1.0f };
        const auto out = render (noise (48000 * 60), p);
        CHECK (finite (out));
        CHECK (peak (out, out.size() - 48000) < 3.0f);
    }
}

TEST (repeatable, "the same song position always renders the same audio")
{
    for (uint64_t seed = 0; seed < 20; ++seed)
    {
        const auto p = everything (seed);
        const auto in = noise (48000);
        CHECK (maxDifference (render (in, p), render (in, p)) == 0.0f);
    }
}

TEST (blockSize, "host block size does not change the result")
{
    for (uint64_t seed = 0; seed < 20; ++seed)
    {
        const auto p = everything (seed);
        const auto in = noise (48000);
        CHECK (maxDifference (render (in, p, 512), render (in, p, 37)) < 1.0e-3f);
    }
}

// Records which effect sounds in each step of the first few loops.
std::vector<Fx> effectsPlayed (const EngineParams& p, int steps)
{
    GlitchEngine e;
    e.prepare (sr);
    std::vector<Fx> seen;
    for (int s = 0; s < steps; ++s)
    {
        auto a = noise (stepSamples);
        run (e, a, p, 500, s * 0.25);
        seen.push_back (e.displayFx());
    }
    return seen;
}

TEST (evolve, "evolve at zero locks the loop, at one it keeps changing")
{
    auto p = plain();
    p.chaos = 0.6f;
    const auto loopsMatch = [&]
    {
        const auto seen = effectsPlayed (p, 48);
        return std::equal (seen.begin(), seen.begin() + 16, seen.begin() + 16)
            && std::equal (seen.begin(), seen.begin() + 16, seen.begin() + 32);
    };
    p.evolve = 0.0f;
    CHECK (loopsMatch());
    p.evolve = 1.0f;
    CHECK (! loopsMatch());
}

TEST (chance, "chance sets how often a step fires")
{
    auto p = plain();
    p.evolve = 1.0f;
    for (auto& s : p.steps)
        s = { Fx::Crush, 0.5f, 0.5f, 0.25f };
    const auto seen = effectsPlayed (p, 800);
    const auto hits = std::count (seen.begin(), seen.end(), Fx::Crush);
    CHECK (hits > 150 && hits < 250);
}

TEST (hold, "hold carries an effect across steps without restarting it")
{
    auto p = plain();
    p.steps[1] = { Fx::Reverse, 0.5f, 0.0f, 1.0f };
    p.steps[2].fx = Fx::Hold;
    GlitchEngine e;
    e.prepare (sr);
    auto a = noise (stepSamples * 3);
    run (e, a, p);
    CHECK (e.displayFx() == Fx::Reverse);
    CHECK (e.displayStep() == 2);
}

TEST (notes, "a held note overrides the pattern and lets go cleanly")
{
    auto p = plain();
    p.steps[1].fx = Fx::Hold; // the awkward case: nothing to resume on release
    GlitchEngine e;
    e.prepare (sr);
    e.noteOn (36, Fx::Gate, 0.0f);
    auto a = noise (stepSamples + 1000);
    run (e, a, p);
    CHECK (peak (a) == 0.0f);
    e.noteOff (36);
    auto b = noise (1000);
    const auto dry = b;
    run (e, b, p, 256, (stepSamples + 1000) * bpm / (60.0 * sr));
    CHECK (e.displayFx() == Fx::None);
    CHECK (maxDifference (b, dry) == 0.0f);
}

TEST (swing, "swing delays every second step")
{
    auto p = plain();
    p.swing = 1.0f;
    p.steps[1] = { Fx::Gate, 0.0f, 0.0f, 1.0f };
    const auto out = render (noise (stepSamples * 2), p);
    CHECK (peak (out, stepSamples, stepSamples * 3 / 2) > 0.4f);
    CHECK (peak (out, stepSamples * 3 / 2 + 1) == 0.0f);
}

TEST (jitter, "a host clock that slips back over a step boundary does not retrigger it")
{
    auto p = plain();
    p.steps[1] = { Fx::Reverse, 0.5f, 0.0f, 1.0f };
    auto a = ramp (stepSamples * 2);
    GlitchEngine e;
    e.prepare (sr);
    const int split = stepSamples + 1;
    const auto samples = [] (int n) { return n * bpm / (60.0 * sr); };
    e.process (a.l.data(), a.r.data(), split, p, { 0.0, bpm, true });
    e.process (a.l.data() + split, a.r.data() + split, 1000, p, { samples (split - 3), bpm, true });

    // Reversing a ramp falls steadily; a retrigger would jump back up.
    for (int i = stepSamples + 1; i < split + 1000; ++i)
        CHECK (a.l[(size_t) i] < a.l[(size_t) i - 1]);
}

TEST (driveLevel, "drive adds dirt without a big jump in loudness")
{
    for (const auto amount : { 0.25f, 0.5f, 1.0f })
    {
        auto p = plain();
        p.drive = amount;
        for (auto& s : p.steps)
            s = { Fx::Reverse, 0.5f, 0.0f, 1.0f };
        const auto in = sine (48000, 200.0, 0.4f);
        const auto out = render (in, p);
        const auto change = 20.0f * std::log10 (rms (out.l, 12000, 48000) / rms (in.l, 12000, 48000));
        if (std::abs (change) >= 5.0f)
            std::printf ("    drive %.2f changed the level by %.1f dB\n", amount, change);
        CHECK (std::abs (change) < 5.0f);
    }
}

TEST (freeRun, "the pattern keeps moving while the transport is stopped")
{
    auto p = plain();
    for (int i = 0; i < maxSteps; i += 2)
        p.steps[(size_t) i] = { Fx::Crush, 0.5f, 0.5f, 1.0f };
    GlitchEngine e;
    e.prepare (sr);
    std::vector<int> steps;
    for (int s = 0; s < 4; ++s)
    {
        auto a = noise (stepSamples);
        for (int pos = 0; pos < a.size(); pos += 500)
            e.process (a.l.data() + pos, a.r.data() + pos, 500, p, { 0.0, bpm, false });
        steps.push_back (e.displayStep());
    }
    CHECK ((steps == std::vector<int> { 0, 1, 2, 3 }));
}

TEST (noAllocations, "process never allocates")
{
    for (uint64_t seed = 0; seed < 20; ++seed)
    {
        const auto p = everything (seed);
        auto a = noise (48000);
        GlitchEngine e;
        e.prepare (sr);
        allocations = 0;
        countAllocations = true;
        run (e, a, p);
        countAllocations = false;
        CHECK (allocations == 0);
    }
}

TEST (sampleRates, "runs at every common sample rate")
{
    for (const auto rate : { 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        GlitchEngine e;
        e.prepare (rate);
        auto p = plain();
        p.chaos = 1.0f;
        p.evolve = 1.0f;
        auto a = noise ((int) rate * 4);
        run (e, a, p);
        CHECK (finite (a));
        CHECK (peak (a) < 4.0f);
    }
}

} // namespace

int main()
{
    int failedTests = 0;
    for (const auto& test : registry())
    {
        const auto before = failures;
        test.body();
        const auto passed = failures == before;
        failedTests += passed ? 0 : 1;
        std::printf ("%s  %s\n", passed ? "ok  " : "FAIL", test.name.c_str());
    }
    std::printf ("\n%d of %d tests passed\n", (int) registry().size() - failedTests, (int) registry().size());
    return failedTests;
}

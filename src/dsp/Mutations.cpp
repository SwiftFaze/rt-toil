#include "Mutations.h"

#include <algorithm>
#include <cmath>

namespace toil
{

namespace
{
constexpr float pi = 3.14159265358979f;
constexpr double twoPi = 6.283185307179586;
constexpr double memorySeconds = 10.0;

float onePole (double sampleRate, double seconds) { return 1.0f - std::exp (-1.0f / (float) (sampleRate * seconds)); }
float noteHz (float midi) { return 440.0f * std::pow (2.0f, (midi - 69.0f) / 12.0f); }

// Soft saturation that leaves small signals alone, for anything inside a loop.
float saturate (float x) { return std::tanh (x); }

float wetOf (const KnobValues& k, Knob knob) { return get (k, knob); }

// The grid cell a beat falls in, for blocks that act on the beat.
int64_t cellOf (double beat, double beats) { return (int64_t) std::floor (beat / beats + 1.0e-9); }
}

//==============================================================================

void Onset::prepare (double sampleRate)
{
    fastCoeff = onePole (sampleRate, 0.0015);
    slowCoeff = onePole (sampleRate, 0.09);
    refractory = (int) (0.06 * sampleRate);
    reset();
}

bool Onset::process (Frame x, float sensitivity)
{
    const auto level = std::max (std::abs (x.l), std::abs (x.r));
    fast += (level - fast) * fastCoeff;
    slow += (level - slow) * slowCoeff;
    if (hold > 0)
    {
        --hold;
        return false;
    }
    const auto ratio = mapping::lerp (4.0f, 1.25f, sensitivity);
    if (fast > slow * ratio && fast > 0.004f)
    {
        hold = refractory;
        return true;
    }
    return false;
}

void Svf::set (double sampleRate, float hz, float q)
{
    const auto g = std::tan (pi * std::clamp (hz, 10.0f, (float) sampleRate * 0.45f) / (float) sampleRate);
    k = 1.0f / q;
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

float Svf::process (float x, float& low, float& high)
{
    const auto v3 = x - ic2;
    const auto v1 = a1 * ic1 + a2 * v3;
    const auto v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    low = v2;
    high = x - k * v1 - v2;
    return v1;
}

//==============================================================================
// Feedback

void Feedback::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    line.prepare (memory, sampleRate, 2.2);
    glide = onePole (sampleRate, 0.05);
}

void Feedback::start (uint64_t, int64_t, const History*)
{
    line.begin (0, nullptr);
    delay = -1.0;
    low = dcIn = dcOut = {};
}

Frame Feedback::process (Frame in, Context& c)
{
    const auto returned = c.from >= 0 && c.outputs != nullptr ? c.outputs[c.from] : c.end;
    line.write (returned);

    double wanted;
    if (switches[0])
    {
        const auto division = mapping::delayDivision (get (knobs, Knob::FbTime));
        wanted = mapping::divisionBeats[(size_t) division] / std::max (1.0e-9, c.beatsPerSample);
    }
    else
    {
        wanted = (double) mapping::feedbackSeconds (get (knobs, Knob::FbTime)) * sampleRate;
    }
    wanted = std::clamp (wanted, 1.0, (double) line.size() - 4.0);
    delay = delay < 0.0 ? wanted : delay + (wanted - delay) * glide;

    auto back = line.read ((double) line.end() - 1.0 - delay);
    const auto tone = mapping::bipolar (get (knobs, Knob::FbTone));
    const auto toneCoeff = mapping::expLerp (0.02f, 0.6f, 1.0f - std::abs (tone));
    const auto drive = std::pow (10.0f, mapping::feedbackDriveDb (get (knobs, Knob::FbDrive)) / 20.0f);
    const auto gain = mapping::feedbackGain (get (knobs, Knob::FbAmount));

    float* sides[2] { &back.l, &back.r };
    for (size_t ch = 0; ch < 2; ++ch)
    {
        auto x = *sides[ch];
        low[ch] += (x - low[ch]) * toneCoeff;
        if (tone < 0.0f)
            x = low[ch];
        else if (tone > 0.0f)
            x = x - low[ch];
        // Drive, then hold it below one, so a loop at full gain screams but stays put.
        x = saturate (x * drive) / std::max (1.0f, std::sqrt (drive));
        // No DC, or it would build up round the loop.
        const auto y = x - dcIn[ch] + 0.995f * dcOut[ch];
        dcIn[ch] = x;
        dcOut[ch] = y;
        *sides[ch] = y;
    }
    return in + back * gain;
}

//==============================================================================
// Roll

void Roll::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, memorySeconds);
    declick.prepare (sampleRate, 0.003);
}

void Roll::start (uint64_t seed, int64_t position, const History* past)
{
    rng = Rng (seed);
    history.begin (position, past);
    declick.reset();
    lastCell = INT64_MIN;
    rolling = false;
    repeat = -1;
}

// Every bar starts clean, so a bar sounds the same however playback got there.
void Roll::resync (uint64_t seed)
{
    rng = Rng (seed);
    if (rolling)
        declick.arm();
    rolling = false;
    lastCell = INT64_MIN;
}

Frame Roll::process (Frame in, Context& c)
{
    history.write (in);
    const auto cell = cellOf (c.beat, 0.5);
    if (cell != lastCell)
    {
        lastCell = cell;
        if (! rolling && rng.uniform() < get (knobs, Knob::RollChance))
        {
            // On a whole beat it can run a beat or two, otherwise half a beat.
            const auto onBeat = cell % 2 == 0;
            const auto pick = rng.uniform();
            lengthBeats = ! onBeat ? 0.5 : pick < 0.45f ? 1.0 : pick < 0.8f ? 0.5 : 2.0;
            rolling = true;
            elapsedBeats = 0.0;
            origin = history.end() - 1;
            repeats = mapping::rollRepeats (get (knobs, Knob::RollRepeats));
            const auto p = (double) mapping::rollCurve (get (knobs, Knob::RollCurve));
            firstSlice = std::pow (1.0 / repeats, p) * lengthBeats / std::max (1.0e-9, c.beatsPerSample);
            repeat = -1;
        }
    }

    auto out = in;
    if (rolling)
    {
        const auto x = elapsedBeats / lengthBeats;
        elapsedBeats += c.beatsPerSample;
        if (x >= 1.0)
        {
            rolling = false;
            declick.arm();
        }
        else
        {
            const auto p = (double) mapping::rollCurve (get (knobs, Knob::RollCurve));
            const auto k = std::min (repeats - 1, (int) std::floor (repeats * std::pow (x, 1.0 / p)));
            if (k != repeat)
            {
                repeat = k;
                head = 0.0;
                if (k > 0)
                    declick.arm();
            }
            const auto semis = std::clamp ((float) k * mapping::rollSemitones (get (knobs, Knob::RollPitch)), -24.0f, 24.0f);
            const auto ratio = (double) mapping::semitonesToRatio (semis);
            const auto reverse = switches[0] && k > 0;
            auto where = reverse ? (double) origin + firstSlice - head : (double) origin + head;
            where = std::clamp (where, (double) origin, (double) history.end() - 1.0);
            head += ratio;
            const auto gain = std::pow (1.0f - 0.3f * get (knobs, Knob::RollFade), (float) k);
            out = history.read (where) * gain;
        }
    }
    return mixFrames (in, declick.process (out), wetOf (knobs, Knob::RollWet));
}

//==============================================================================
// Laser

void Laser::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
    onset.prepare (sampleRate);
}

void Laser::start (uint64_t, int64_t, const History*)
{
    for (auto& side : state)
        side.fill (0.0f);
    onset.reset();
    sweep = 0.0f;
    last = {};
    stagesNow = (float) mapping::laserStages (get (knobs, Knob::LaserZap));
}

Frame Laser::process (Frame in, Context&)
{
    if (onset.process (in, 0.6f))
        sweep = 1.0f;
    sweepFall = std::exp (-4.0f / (float) (sampleRate * mapping::laserSeconds (get (knobs, Knob::LaserTime))));
    sweep *= sweepFall;

    const auto hz = std::min (mapping::laserHz (get (knobs, Knob::LaserPitch))
                                * std::pow (2.0f, mapping::laserSweepOctaves (get (knobs, Knob::LaserSweep)) * sweep),
                              (float) sampleRate * 0.45f);
    const auto t = std::tan (pi * hz / (float) sampleRate);
    const auto a = (t - 1.0f) / (t + 1.0f);
    // Stages fade in and out one at a time, so turning Zap doesn't click.
    stagesNow += ((float) mapping::laserStages (get (knobs, Knob::LaserZap)) - stagesNow) * 0.002f;
    const auto whole = (int) stagesNow;
    const auto part = stagesNow - (float) whole;
    const auto feedback = 0.85f * get (knobs, Knob::LaserFeedback);

    Frame out;
    const float inputs[2] { in.l + saturate (last.l * feedback), in.r + saturate (last.r * feedback) };
    float* outs[2] { &out.l, &out.r };
    for (size_t ch = 0; ch < 2; ++ch)
    {
        auto x = inputs[ch];
        auto& z = state[ch];
        float before = x;
        for (int s = 0; s <= std::min (whole, maxStages - 1); ++s)
        {
            before = x;
            const auto y = a * x + z[(size_t) s];
            z[(size_t) s] = x - a * y;
            x = y;
        }
        // The last stage counts only as far as it has faded in.
        *outs[ch] = whole >= maxStages ? x : mapping::lerp (before, x, part);
    }
    last = out;
    return mixFrames (in, out, wetOf (knobs, Knob::LaserWet));
}

//==============================================================================
// Mouth

namespace
{
struct Vowel { float f[3], g[3]; };
constexpr std::array<Vowel, 5> vowels {{
    { { 800.0f, 1150.0f, 2900.0f }, { 1.0f, 0.63f, 0.1f } },  // A
    { { 400.0f, 1600.0f, 2700.0f }, { 1.0f, 0.35f, 0.18f } }, // E
    { { 270.0f, 2140.0f, 2950.0f }, { 1.0f, 0.25f, 0.2f } },  // I
    { { 450.0f, 800.0f, 2830.0f }, { 1.0f, 0.28f, 0.08f } },  // O
    { { 325.0f, 700.0f, 2530.0f }, { 1.0f, 0.25f, 0.05f } },  // U
}};
}

void Mouth::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
}

void Mouth::start (uint64_t seed, int64_t, const History*)
{
    rng = Rng (seed);
    for (auto& side : formants)
        for (auto& f : side)
            f.reset();
    lastCell = INT64_MIN;
    offset = offsetTarget = 0.0f;
    vowel = get (knobs, Knob::MouthVowel) * 4.0f;
    coefficientsIn = 0;
}

Frame Mouth::process (Frame in, Context& c)
{
    const auto talk = mapping::mouthTalk (get (knobs, Knob::MouthTalk));
    if (talk > 0)
    {
        const auto cell = cellOf (c.beat, mapping::talkBeats[(size_t) talk]);
        if (cell != lastCell)
        {
            lastCell = cell;
            offsetTarget = rng.uniform() * 4.0f;
        }
    }
    else
    {
        offsetTarget = 0.0f;
    }

    // Glide slides between vowels over most of a step; otherwise they change at once.
    const auto stepSeconds = talk > 0 ? mapping::talkBeats[(size_t) talk] / std::max (1.0e-9, c.beatsPerSample) / sampleRate : 0.1;
    const auto slide = onePole (sampleRate, switches[0] ? stepSeconds * 0.35 : 0.004);
    offset += (offsetTarget - offset) * slide;

    if (coefficientsIn-- <= 0)
    {
        coefficientsIn = 15;
        // Talking moves around the set vowel; past U it comes round to A again.
        auto v = std::fmod (get (knobs, Knob::MouthVowel) * 4.0f + offset, 5.0f);
        vowel = v;
        const auto i = (int) v;
        const auto t = v - (float) i;
        const auto& a = vowels[(size_t) i];
        const auto& b = vowels[(size_t) ((i + 1) % 5)];
        const auto shift = mapping::mouthShift (get (knobs, Knob::MouthSize));
        const auto q = mapping::mouthQ (get (knobs, Knob::MouthResonance));
        for (auto& side : formants)
            for (size_t f = 0; f < 3; ++f)
                side[f].set (sampleRate, mapping::lerp (a.f[f], b.f[f], t) * shift, q * (f == 0 ? 0.6f : 1.0f));
    }

    const auto i = (int) vowel;
    const auto t = vowel - (float) i;
    const auto& a = vowels[(size_t) i % 5];
    const auto& b = vowels[(size_t) ((i + 1) % 5)];
    Frame out;
    const float inputs[2] { in.l, in.r };
    float* outs[2] { &out.l, &out.r };
    for (size_t ch = 0; ch < 2; ++ch)
    {
        auto sum = 0.0f;
        for (size_t f = 0; f < 3; ++f)
        {
            float lowOut, highOut;
            const auto band = formants[ch][f].process (inputs[ch], lowOut, highOut);
            sum += band * formants[ch][f].k * mapping::lerp (a.g[f], b.g[f], t);
        }
        *outs[ch] = sum * 2.5f;
    }
    return mixFrames (in, out, wetOf (knobs, Knob::MouthWet));
}

//==============================================================================
// Sieve

void Sieve::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
    stft.prepare (orderForSeconds (sampleRate, 0.0427));
    level.assign ((size_t) stft.bins(), 0.0f);
    sorted.assign ((size_t) stft.bins(), 0.0f);
    kept.assign ((size_t) stft.bins(), 0);
    dry.assign ((size_t) stft.size(), {});
}

void Sieve::start (uint64_t seed, int64_t, const History*)
{
    rng = Rng (seed);
    stft.reset();
    std::fill (dry.begin(), dry.end(), Frame {});
    std::fill (kept.begin(), kept.end(), (uint8_t) 0);
    dryAt = 0;
    holdLeft = 0;
}

void Sieve::edit (Fft::Complex* left, Fft::Complex* right)
{
    const auto bins = (size_t) stft.bins();
    if (holdLeft-- <= 0)
    {
        const auto seconds = mapping::sieveHoldSeconds (get (knobs, Knob::SieveHold));
        holdLeft = (int) (seconds * (float) sampleRate / (float) stft.hopSize());
        for (size_t k = 0; k < bins; ++k)
            level[k] = std::norm (left[k]) + std::norm (right[k]);
        // The loudest few, found without sorting the whole spectrum.
        const auto keep = std::min ((size_t) mapping::sievePartials (get (knobs, Knob::SieveKeep)), bins);
        std::copy (level.begin(), level.end(), sorted.begin());
        std::nth_element (sorted.begin(), sorted.begin() + (std::ptrdiff_t) (keep - 1), sorted.end(), std::greater<float>());
        const auto threshold = std::max (sorted[keep - 1], 1.0e-12f);
        for (size_t k = 0; k < bins; ++k)
            kept[k] = level[k] >= threshold ? 1 : 0;
    }

    const auto flicker = 0.8f * get (knobs, Knob::SieveFlicker);
    const auto noise = get (knobs, Knob::SieveNoise);
    for (size_t k = 0; k < bins; ++k)
    {
        if (kept[k] == 0 || rng.uniform() < flicker)
        {
            left[k] = right[k] = {};
            continue;
        }
        if (noise > 0.0f && rng.uniform() < noise)
        {
            const auto turn = std::polar (1.0f, (float) twoPi * rng.uniform());
            left[k] *= turn;
            right[k] *= turn;
        }
    }
}

Frame Sieve::process (Frame in, Context&)
{
    const auto wet = stft.process (in, [this] (auto* l, auto* r) { edit (l, r); });
    // The dry sound waits as long as the transform, so the two line up.
    const auto late = dry[dryAt];
    dry[dryAt] = in;
    dryAt = (dryAt + 1) % dry.size();
    return mixFrames (late, wet, wetOf (knobs, Knob::SieveWet));
}

//==============================================================================
// Dive

void Dive::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, memorySeconds);
    declick.prepare (sampleRate, 0.004);
    onset.prepare (sampleRate);
}

void Dive::start (uint64_t, int64_t position, const History* past)
{
    history.begin (position, past);
    declick.reset();
    onset.reset();
    diving = false;
    lastBeat = INT64_MIN;
}

double Dive::ratioAt (double t) const
{
    const auto x = std::clamp (t / length, 0.0, 1.0);
    return std::pow (2.0, (double) semitones * std::pow (x, (double) curve) / 12.0);
}

Frame Dive::process (Frame in, Context& c)
{
    history.write (in);
    const auto beat = cellOf (c.beat, 1.0);
    const auto newBeat = beat != lastBeat && lastBeat != INT64_MIN;
    lastBeat = beat;
    const auto hit = onset.process (in, get (knobs, Knob::DiveSense));
    const auto trigger = switches[0] ? newBeat : hit;

    if (trigger)
    {
        semitones = mapping::diveSemitones (get (knobs, Knob::DiveDepth));
        length = (double) mapping::diveSeconds (get (knobs, Knob::DiveTime)) * sampleRate;
        curve = mapping::diveCurve (get (knobs, Knob::DiveCurve));
        // Going up reads faster than the sound arrives, so start far enough back to
        // finish on time.
        auto lead = 0.0;
        for (double t = 0.0; t < length; t += 64.0)
            lead += std::max (0.0, ratioAt (t) - 1.0) * 64.0;
        head = (double) history.end() - 1.0 - lead;
        elapsed = 0.0;
        diving = std::abs (semitones) > 0.05f;
        declick.arm();
    }

    auto out = in;
    if (diving)
    {
        if (elapsed >= length)
        {
            diving = false;
            declick.arm();
        }
        else
        {
            out = history.read (std::min (head, (double) history.end() - 1.0));
            head += ratioAt (elapsed);
            elapsed += 1.0;
        }
    }
    return mixFrames (in, declick.process (out), wetOf (knobs, Knob::DiveWet));
}

//==============================================================================
// Split

void Split::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
    declick.prepare (sampleRate, 0.003);
    line.assign ((size_t) (0.03 * sampleRate) + 2, {});
}

void Split::start (uint64_t seed, int64_t, const History*)
{
    rng = Rng (seed);
    declick.reset();
    std::fill (line.begin(), line.end(), Frame {});
    at = 0;
    lastCell = INT64_MIN;
    move = Move::Stay;
}

Frame Split::process (Frame in, Context& c)
{
    line[at] = in;
    const auto lateBy = (size_t) std::max (1.0f, mapping::splitHaasSeconds (get (knobs, Knob::SplitHaas)) * (float) sampleRate);
    const auto late = line[(at + line.size() - std::min (lateBy, line.size() - 1)) % line.size()];
    at = (at + 1) % line.size();

    const auto cell = cellOf (c.beat, mapping::splitBeats[(size_t) mapping::splitRate (get (knobs, Knob::SplitRate))]);
    if (cell != lastCell)
    {
        lastCell = cell;
        auto next = Move::Stay;
        if (rng.uniform() < get (knobs, Knob::SplitChaos))
        {
            if (rng.uniform() < get (knobs, Knob::SplitHollow) * 0.6f)
                next = Move::Hollow;
            else
                next = (Move) rng.range (1, 7);
        }
        if (next != move)
            declick.arm();
        move = next;
    }

    const auto mid = (in.l + in.r) * 0.5f;
    Frame out = in;
    switch (move)
    {
        case Move::Stay:      break;
        case Move::Swap:      out = { in.r, in.l }; break;
        case Move::Left:      out = { mid * 1.4f, 0.0f }; break;
        case Move::Right:     out = { 0.0f, mid * 1.4f }; break;
        case Move::Mono:      out = { mid, mid }; break;
        case Move::Hollow:    out = { in.l, -in.r }; break;
        case Move::LateLeft:  out = { late.l, in.r }; break;
        case Move::LateRight: out = { in.l, late.r }; break;
    }
    return mixFrames (in, declick.process (out), wetOf (knobs, Knob::SplitWet));
}

//==============================================================================
// Code

void Code::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
    gainCoeff = onePole (sampleRate, 0.002);
    cutoffCoeff = onePole (sampleRate, 0.003);
}

void Code::start (uint64_t seed, int64_t, const History*)
{
    seed_ = seed;
    for (auto& f : filter)
        f.reset();
    lastStep = INT64_MIN;
    gain = 0.0f;
    cutoff = cutoffTarget = 20000.0f;
    highPass = false;
    coefficientsIn = 0;
}

Frame Code::process (Frame in, Context& c)
{
    const auto steps = mapping::codeSteps (get (knobs, Knob::CodeSteps));
    const auto hits = mapping::codeHits (get (knobs, Knob::CodeHits), steps);
    const auto rotate = mapping::codeRotate (get (knobs, Knob::CodeRotate), steps);
    const auto stepBeats = mapping::codeBeats[(size_t) mapping::codeSize (get (knobs, Knob::CodeSize))];

    const auto position = c.beat / stepBeats;
    const auto step = (int64_t) std::floor (position + 1.0e-9);
    const auto phase = (float) (position - (double) step);
    const auto index = (int) (((step % steps) + steps) % steps);
    // Bresenham's way of spreading the hits as evenly as they go.
    const auto hit = (((index + rotate) % steps) * hits) % steps < hits;
    auto open = hit && phase < get (knobs, Knob::CodeGate);
    if (switches[0])
        open = ! open;

    if (step != lastStep)
    {
        lastStep = step;
        const auto amount = get (knobs, Knob::CodeFilter);
        Rng dice (hashOf (seed_, (uint64_t) step, 77));
        highPass = amount > 0.0f && dice.uniform() < 0.3f;
        const auto where = dice.uniform() * amount;
        cutoffTarget = amount <= 0.0f ? 20000.0f : highPass ? mapping::expLerp (20.0f, 3000.0f, where) : mapping::expLerp (18000.0f, 250.0f, where);
    }
    gain += ((open ? 1.0f : 0.0f) - gain) * gainCoeff;
    cutoff += (cutoffTarget - cutoff) * cutoffCoeff;
    if (coefficientsIn-- <= 0)
    {
        coefficientsIn = 15;
        for (auto& f : filter)
            f.set (sampleRate, cutoff, 0.9f);
    }

    Frame out;
    float low, high;
    filter[0].process (in.l, low, high);
    out.l = highPass ? high : low;
    filter[1].process (in.r, low, high);
    out.r = highPass ? high : low;
    if (get (knobs, Knob::CodeFilter) <= 0.0f)
        out = in;
    return out * gain;
}

//==============================================================================
// Rewind

void Rewind::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    history.prepare (memory, sampleRate, memorySeconds);
    declick.prepare (sampleRate, 0.004);
}

void Rewind::start (uint64_t seed, int64_t position, const History* past)
{
    rng = Rng (seed);
    history.begin (position, past);
    declick.reset();
    spinning = false;
    lastBeat = INT64_MIN;
}

void Rewind::resync (uint64_t seed)
{
    rng = Rng (seed);
    if (spinning)
        declick.arm();
    spinning = false;
    lastBeat = INT64_MIN;
}

Frame Rewind::process (Frame in, Context& c)
{
    history.write (in);
    const auto beat = cellOf (c.beat, 1.0);
    if (beat != lastBeat)
    {
        lastBeat = beat;
        if (! spinning && rng.uniform() < get (knobs, Knob::RewindChance))
        {
            spinning = true;
            head = (double) history.end() - 1.0;
            speed = 1.0;
            back = (double) mapping::rewindBeats (get (knobs, Knob::RewindLength)) / std::max (1.0e-9, c.beatsPerSample);
            back = std::min (back, (double) history.reach() - 2.0);
            target = head - back;
            spin = (double) mapping::rewindSpin (get (knobs, Knob::RewindSpin));
            ramp = (0.02 + 0.6 * (double) get (knobs, Knob::RewindBrake)) * sampleRate;
        }
    }

    auto out = in;
    if (spinning)
    {
        // The hand stops the record, then throws it backwards.
        speed = std::max (-spin, speed - (1.0 + spin) / ramp);
        head = std::min (head + speed, (double) history.end() - 1.0);
        out = history.read (head);
        if (head <= target || back <= 0.0)
        {
            spinning = false;
            declick.arm();
            out = in;
        }
    }
    return mixFrames (in, declick.process (out), wetOf (knobs, Knob::RewindWet));
}

//==============================================================================
// Spiral

namespace
{
// Two allpass paths 90 degrees apart across the audio band (Olli Niemitalo's design).
constexpr std::array<float, 4> pathA { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
constexpr std::array<float, 4> pathB { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
}

void Spiral::Hilbert::process (float x, float& real, float& imaginary)
{
    auto a = x;
    for (size_t i = 0; i < 4; ++i)
    {
        const auto c = pathA[i] * pathA[i];
        const auto y = c * (a + y2[i]) - x2[i];
        x2[i] = x1[i];
        x1[i] = a;
        y2[i] = y1[i];
        y1[i] = y;
        a = y;
    }
    auto b = x;
    for (size_t i = 0; i < 4; ++i)
    {
        const auto c = pathB[i] * pathB[i];
        const auto y = c * (b + w2[i]) - u2[i];
        u2[i] = u1[i];
        u1[i] = b;
        w2[i] = w1[i];
        w1[i] = y;
        b = y;
    }
    real = delayed;
    delayed = a;
    imaginary = b;
}

void Spiral::prepare (double newSampleRate, Memory& memory)
{
    sampleRate = newSampleRate;
    line.prepare (memory, sampleRate, 0.7);
    declick.prepare (sampleRate, 0.004);
}

void Spiral::start (uint64_t, int64_t, const History*)
{
    line.begin (0, nullptr);
    for (auto& h : hilbert)
        h.reset();
    phase = {};
    delay = -1.0;
    declick.reset();
}

Frame Spiral::process (Frame in, Context&)
{
    const auto wanted = std::clamp ((double) mapping::spiralSeconds (get (knobs, Knob::SpiralDelay)) * sampleRate, 1.0, (double) line.size() - 4.0);
    delay = delay < 0.0 ? wanted : delay + (wanted - delay) * 0.0005;
    const auto back = line.read ((double) line.end() - delay);

    const auto hz = (double) mapping::spiralHz (get (knobs, Knob::SpiralShift));
    const auto spread = (double) get (knobs, Knob::SpiralSpread);
    const double shifts[2] { hz, hz * (1.0 - 2.0 * spread) };
    const float ins[2] { back.l, back.r };
    float shifted[2] {};
    for (size_t ch = 0; ch < 2; ++ch)
    {
        float re, im;
        hilbert[ch].process (ins[ch], re, im);
        phase[ch] = std::fmod (phase[ch] + twoPi * shifts[ch] / sampleRate, twoPi);
        shifted[ch] = re * (float) std::cos (phase[ch]) + im * (float) std::sin (phase[ch]);
    }
    const Frame turned { shifted[0], shifted[1] };
    const auto feedback = 0.95f * get (knobs, Knob::SpiralFeedback);
    line.write ({ saturate (in.l + turned.l * feedback), saturate (in.r + turned.r * feedback) });
    return mixFrames (in, declick.process (turned), wetOf (knobs, Knob::SpiralWet));
}

//==============================================================================
// Ring

void Ring::prepare (double newSampleRate, Memory&)
{
    sampleRate = newSampleRate;
    declick.prepare (sampleRate, 0.004);
}

void Ring::start (uint64_t seed, int64_t, const History*)
{
    rng = Rng (seed);
    phase = 0.0;
    offset = 0.0f;
    declick.reset();
    note = mapping::ringNote (get (knobs, Knob::RingNote));
    lastCell = INT64_MIN;
}

Frame Ring::process (Frame in, Context& c)
{
    const auto rate = mapping::ringRate (get (knobs, Knob::RingRate));
    if (rate > 0)
    {
        const auto cell = cellOf (c.beat, mapping::ringBeats[(size_t) rate]);
        if (cell != lastCell)
        {
            lastCell = cell;
            const auto reach = mapping::ringJump (get (knobs, Knob::RingJump));
            offset = mapping::snapSemitones (rng.bipolar() * reach);
        }
    }
    else
    {
        offset = 0.0f;
    }

    const auto target = mapping::ringNote (get (knobs, Knob::RingNote)) + offset;
    const auto glide = mapping::ringGlideSeconds (get (knobs, Knob::RingGlide));
    note = glide <= 0.0f ? target : note + (target - note) * onePole (sampleRate, glide);

    phase = std::fmod (phase + twoPi * (double) noteHz (note) / sampleRate, twoPi);
    const auto drive = 1.0f + 20.0f * get (knobs, Knob::RingShape);
    const auto carrier = std::tanh ((float) std::sin (phase) * drive) / std::tanh (drive);
    return mixFrames (in, declick.process (in * carrier), wetOf (knobs, Knob::RingWet));
}

} // namespace toil

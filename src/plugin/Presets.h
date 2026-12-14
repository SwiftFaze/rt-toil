#pragma once

#include "../dsp/GlitchEngine.h"

#include <vector>

namespace skitter
{

struct Preset
{
    const char* name;
    int rate; // index into the Rate parameter: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
    int length;
    float swing, chaos, evolve, feedback, drive, smoothMs, mix;
    std::vector<StepSpec> steps; // missing steps are empty
};

inline const std::vector<Preset>& factoryPresets()
{
    using F = Fx;
    static const std::vector<Preset> presets {
        { "Init", 3, 16, 0.0f, 0.0f, 0.25f, 0.0f, 0.0f, 2.0f, 1.0f, {} },

        { "Broken Drummer", 3, 16, 0.15f, 0.05f, 0.5f, 0.0f, 0.1f, 1.5f, 1.0f,
          { {}, {}, {}, { F::Stutter, 0.27f, 0.5f, 0.7f },
            {}, {}, { F::Shuffle, 0.4f, 0.15f, 0.8f }, { F::Shuffle, 0.2f, 0.3f, 0.6f },
            {}, { F::Reverse, 0.5f, 0.0f, 0.5f }, {}, { F::Stutter, 0.45f, 0.65f, 0.8f },
            {}, { F::Shuffle, 0.6f, 0.3f, 0.9f }, { F::Stutter, 0.36f, 0.3f, 0.7f }, { F::Stutter, 0.64f, 0.8f } } },

        { "Hyperglitch", 5, 16, 0.0f, 0.4f, 1.0f, 0.2f, 0.25f, 0.5f, 1.0f,
          { {}, { F::Stutter, 0.6f, 0.85f }, { F::Databend, 0.7f, 0.8f }, {},
            { F::BufferFm, 0.6f, 0.6f }, { F::Hold }, { F::Stutter, 0.9f, 0.2f }, { F::Gate, 0.4f, 0.5f },
            {}, { F::Resonate, 0.75f, 0.8f }, { F::Crush, 0.7f, 0.6f }, { F::Shuffle, 0.8f, 0.6f },
            { F::Freeze, 0.6f, 0.8f }, { F::Hold }, { F::Grains, 0.9f, 0.7f }, { F::Stutter, 1.0f, 0.9f } } },

        { "Found Sound", 1, 16, 0.2f, 0.1f, 0.6f, 0.45f, 0.2f, 5.0f, 1.0f,
          { {}, { F::Shuffle, 0.5f, 0.3f }, {}, { F::Resonate, 0.3f, 0.7f },
            { F::Tape, 0.8f, 0.2f }, { F::Shuffle, 0.9f, 0.45f }, {}, { F::Grains, 0.45f, 0.5f },
            { F::Reverse, 0.35f, 0.2f }, {}, { F::BufferFm, 0.15f, 0.45f }, { F::Shuffle, 0.7f, 0.6f },
            {}, { F::Resonate, 0.45f, 0.85f, 0.7f }, { F::Tape, 0.9f, 0.8f }, { F::Stutter, 0.3f, 0.25f } } },

        { "Codec Rot", 3, 12, 0.0f, 0.1f, 0.8f, 0.3f, 0.0f, 3.0f, 1.0f,
          { { F::Freeze, 0.5f, 0.55f }, { F::Hold }, {}, { F::Databend, 0.5f, 0.6f },
            { F::Crush, 0.55f, 0.3f }, {}, { F::Freeze, 0.5f, 0.85f }, { F::Databend, 0.9f, 0.85f },
            {}, { F::Freeze, 0.62f, 0.7f }, { F::Hold }, { F::Databend, 0.7f, 0.4f } } },

        { "Metal Mouth", 3, 16, 0.0f, 0.15f, 0.5f, 0.15f, 0.5f, 2.0f, 1.0f,
          { { F::BufferFm, 0.35f, 0.5f }, { F::Hold }, { F::BufferFm, 0.6f, 0.4f }, { F::Resonate, 0.4f, 0.7f },
            {}, { F::BufferFm, 0.8f, 0.7f }, { F::Crush, 0.5f, 0.2f }, { F::BufferFm, 0.2f, 0.8f },
            { F::Resonate, 0.2f, 0.8f }, { F::Hold }, { F::BufferFm, 0.45f, 0.6f }, { F::Stutter, 0.8f, 0.3f },
            { F::BufferFm, 0.7f, 0.5f }, {}, { F::Resonate, 0.6f, 0.9f }, { F::BufferFm, 1.0f, 0.9f } } },

        { "Tape Eater", 1, 8, 0.0f, 0.0f, 0.3f, 0.5f, 0.15f, 6.0f, 1.0f,
          { {}, {}, { F::Reverse, 0.5f, 0.2f }, { F::Tape, 1.0f, 0.3f },
            { F::Tape, 0.7f, 0.75f }, {}, { F::Reverse, 0.25f, 0.0f }, { F::Tape, 0.9f, 0.05f } } },

        { "Ice Field", 0, 8, 0.0f, 0.0f, 0.4f, 0.6f, 0.0f, 18.0f, 0.85f,
          { { F::Freeze, 0.5f, 0.6f }, { F::Hold }, { F::Grains, 0.1f, 0.7f }, { F::Hold },
            { F::Freeze, 0.75f, 0.8f }, { F::Hold }, { F::Grains, 0.3f, 0.9f }, { F::Freeze, 0.25f, 0.5f } } },

        { "Zap Kit", 3, 16, 0.1f, 0.1f, 0.7f, 0.0f, 0.3f, 1.0f, 1.0f,
          { {}, { F::Stutter, 0.91f, 0.1f }, {}, { F::Resonate, 0.9f, 0.6f },
            {}, {}, { F::Stutter, 1.0f, 0.95f }, { F::Gate, 0.3f, 0.6f },
            {}, { F::Resonate, 0.65f, 0.5f }, { F::Stutter, 0.82f, 0.9f }, {},
            { F::BufferFm, 0.9f, 0.8f }, {}, { F::Stutter, 0.73f, 0.05f }, { F::Stutter, 0.91f, 1.0f } } },
    };
    return presets;
}

} // namespace skitter

#pragma once

#include <vector>
#include <array>

// Integer delay that keeps the Dry and Delta taps aligned with the oversampled
// wet path, so parallel blending never comb-filters.
class LatencyDelay
{
public:
    void prepare (int latencySamples)
    {
        length = latencySamples;
        for (auto& b : buffers)
            b.assign ((size_t) (length + 1), 0.0f);
        pos = 0;
    }

    void reset()
    {
        for (auto& b : buffers)
            std::fill (b.begin(), b.end(), 0.0f);
        pos = 0;
    }

    // Call once per channel, then advance() once per frame
    inline float process (int ch, float x) noexcept
    {
        if (length == 0)
            return x;

        auto& b = buffers[(size_t) ch];
        b[(size_t) pos] = x;
        const int readPos = pos == length ? 0 : pos + 1;
        return b[(size_t) readPos];
    }

    inline void advance() noexcept
    {
        if (length > 0)
            pos = pos == length ? 0 : pos + 1;
    }

private:
    std::array<std::vector<float>, 2> buffers;
    int length = 0, pos = 0;
};

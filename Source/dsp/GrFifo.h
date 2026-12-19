#pragma once

#include <juce_core/juce_core.h>
#include <array>

// Lock-free single-producer/single-consumer stream of (beat position, GR) points
// from the audio thread to the GR trace view. No locks, no allocation.
struct GrPoint
{
    double ppq = 0.0;
    float grDb = 0.0f;
};

class GrFifo
{
public:
    void push (const GrPoint& p) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0)      data[(size_t) s1] = p;
        else if (n2 > 0) data[(size_t) s2] = p;
        fifo.finishedWrite (n1 + n2);
    }

    int pull (GrPoint* dest, int maxPoints) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (maxPoints, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) dest[i] = data[(size_t) (s1 + i)];
        for (int i = 0; i < n2; ++i) dest[n1 + i] = data[(size_t) (s2 + i)];
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

private:
    static constexpr int capacity = 4096;
    juce::AbstractFifo fifo { capacity };
    std::array<GrPoint, capacity> data {};
};

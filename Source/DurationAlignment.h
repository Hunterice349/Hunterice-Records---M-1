#pragma once
#include <JuceHeader.h>
#include <cmath>

namespace m1 {

enum class DurationAlignmentMode : int {
    RepeatShort = 0,
    PitchPreservingStretch = 1
};

struct DurationAlignment {
    int repeatCount = 1;
    double playbackScale = 1.0;
    bool valid = false;
};

// A repeat is allowed only for a near-integer duration ratio. This avoids
// cutting a phrase at an arbitrary point or silently changing its structure.
inline DurationAlignment calculateDurationAlignment(double durationA,
                                                      double durationB,
                                                      DurationAlignmentMode mode) noexcept {
    DurationAlignment result;
    if (!std::isfinite(durationA) || !std::isfinite(durationB) ||
        durationA <= 0.0 || durationB <= 0.0)
        return result;

    result.valid = true;
    const double shorter = juce::jmin(durationA, durationB);
    const double longer = juce::jmax(durationA, durationB);
    const double ratio = longer / shorter;

    if (mode == DurationAlignmentMode::RepeatShort) {
        const int repeats = juce::jmax(1, juce::roundToInt(ratio));
        // Permit only clean integer relationships (1x..8x).
        if (repeats <= 8 && std::abs(ratio - static_cast<double>(repeats)) <= 0.01) {
            result.repeatCount = repeats;
        } else {
            result.valid = false;
        }
        return result;
    }

    // The shorter deck is slowed to occupy the longer deck's full timeline.
    // The processor's existing pitch-compensation stage must counter this
    // playback-rate change to preserve the original musical pitch.
    result.playbackScale = shorter / longer;
    return result;
}

} // namespace m1

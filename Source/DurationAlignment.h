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

    // Stretch is performed by changing playback rate and compensating pitch.
    // The current real-time renderer and pitch shifter support at most a 4:1
    // rate change; reject larger duration gaps instead of silently clamping.
    if (ratio > 4.0) {
        result.valid = false;
        return result;
    }
    result.playbackScale = shorter / longer;
    return result;
}

// Apply stretch only when the final rate remains inside the renderer's
// supported range. Returning the base rate on failure keeps audio and playhead
// timing consistent rather than letting the renderer clamp one but not the other.
inline double durationAlignedPlaybackRatio(double basePlaybackRatio,
                                           double durationA,
                                           double durationB,
                                           int deck,
                                           DurationAlignmentMode mode) noexcept {
    if (!std::isfinite(basePlaybackRatio) || deck < 0 || deck > 1)
        return 1.0;
    const auto alignment = calculateDurationAlignment(durationA, durationB, mode);
    if (!alignment.valid || mode != DurationAlignmentMode::PitchPreservingStretch)
        return basePlaybackRatio;
    const double ownDuration = deck == 0 ? durationA : durationB;
    const double longer = juce::jmax(durationA, durationB);
    if (ownDuration >= longer)
        return basePlaybackRatio;
    const double adjusted = basePlaybackRatio * alignment.playbackScale;
    return std::isfinite(adjusted) && adjusted >= 0.25 && adjusted <= 4.0
        ? adjusted : basePlaybackRatio;
}

} // namespace m1

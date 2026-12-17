#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <limits>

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

// Repeat the shorter deck until the longer deck reaches its end. The final
// repetition may be partial, but the original source is always played in full
// at least once; non-integer duration ratios must not disable synchronization.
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
        // Number of passes needed to cover the common timeline. Playback
        // wraps continuously and the longer deck defines the exact end time.
        // Saturate the display/count field for pathological duration ratios;
        // the audio renderer itself uses a wrap flag, not this integer loop.
        const double requiredPasses = std::ceil(ratio);
        result.repeatCount = requiredPasses >= static_cast<double>(std::numeric_limits<int>::max())
            ? std::numeric_limits<int>::max()
            : juce::jmax(1, static_cast<int>(requiredPasses));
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


 // Keep the audio renderer and transport display on exactly the same deck
 // selection rule. Only the shorter deck repeats; the longer deck defines
 // the shared end time. Invalid/equal durations never enable auto-repeat.
 inline bool isShorterDeck(double durationA, double durationB, int deck) noexcept {
     if (!std::isfinite(durationA) || !std::isfinite(durationB) ||
         durationA <= 0.0 || durationB <= 0.0 || deck < 0 || deck > 1 ||
         durationA == durationB)
         return false;
     return deck == 0 ? durationA < durationB : durationB < durationA;
 }

 inline bool shouldRepeatDeck(double durationA, double durationB, int deck) noexcept {
     if (!isShorterDeck(durationA, durationB, deck))
         return false;
     const auto alignment = calculateDurationAlignment(
         durationA, durationB, DurationAlignmentMode::RepeatShort);
     return alignment.valid && alignment.repeatCount > 1;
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

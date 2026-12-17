#pragma once
#include <JuceHeader.h>
namespace m1 {
// Each deck's BPM target proposes a playback duration. With both decks loaded,
// their proposals are combined into one common duration for exact A/B alignment.
// The 0.25x..4x limits preserve the pitch shifter's supported operating range.
// Both decks use one shared target BPM (targetBpmA). Each source is
// time-stretched to a common output duration; no source samples are trimmed.
// The common duration is derived from each source's detected beat rate at the
// shared target. If the clips contain different beat counts, this is a
// duration compromise: exact equal BPM and equal full-length duration cannot
// both be mathematically guaranteed for different beat counts.
inline double alignedPlaybackRatio(int deck,
                                   double durationA, double targetBpmA, double detectedBpmA,
                                   double durationB, double targetBpmB, double detectedBpmB) noexcept {
    const auto validDuration = [](double value) { return std::isfinite(value) && value > 0.0; };
    const auto safeRatio = [](double value) {
        return std::isfinite(value) ? juce::jlimit(0.25, 4.0, value) : 1.0;
    };
    const bool hasA = validDuration(durationA);
    const bool hasB = validDuration(durationB);
    const double commonTarget = juce::jlimit(20.0, 400.0,
        std::isfinite(targetBpmA) ? targetBpmA : 120.0);
    if (!hasA && !hasB) {
        const double detected = deck == 0 ? detectedBpmA : detectedBpmB;
        return safeRatio(commonTarget / juce::jmax(1.0, detected));
    }
    const double detectedA = juce::jmax(1.0, std::isfinite(detectedBpmA) ? detectedBpmA : 120.0);
    const double detectedB = juce::jmax(1.0, std::isfinite(detectedBpmB) ? detectedBpmB : 120.0);
    if (hasA && hasB) {
        const double targetDurationA = durationA * detectedA / commonTarget;
        const double targetDurationB = durationB * detectedB / commonTarget;
        const double commonDuration = 0.5 * (targetDurationA + targetDurationB);
        return safeRatio((deck == 0 ? durationA : durationB) / commonDuration);
    }
    const double duration = hasA ? durationA : durationB;
    const double detected = hasA ? detectedA : detectedB;
    return safeRatio(commonTarget / detected);
}

struct BpmResult {
    double bpm = 0.0;
    float confidence = 0.0f;
    bool valid() const noexcept { return bpm >= 60.0 && bpm <= 200.0 && confidence > 0.0f; }
};
BpmResult detectBpm(const juce::AudioBuffer<float>& audio, double sampleRate);
}

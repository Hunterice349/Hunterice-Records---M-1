#pragma once
#include <JuceHeader.h>
namespace m1 {
// Each deck's BPM target proposes a playback duration. With both decks loaded,
// their proposals are combined into one common duration for exact A/B alignment.
// The 0.25x..4x limits preserve the pitch shifter's supported operating range.
inline double alignedPlaybackRatio(int deck,
                                   double durationA, double targetBpmA, double detectedBpmA,
                                   double durationB, double targetBpmB, double detectedBpmB) noexcept {
    const auto validDuration = [](double value) { return std::isfinite(value) && value > 0.0; };
    const auto safeRatio = [](double value) {
        return std::isfinite(value) ? juce::jlimit(0.25, 4.0, value) : 1.0;
    };
    const bool hasA = validDuration(durationA);
    const bool hasB = validDuration(durationB);
    if (!hasA && !hasB) {
        const double target = deck == 0 ? targetBpmA : targetBpmB;
        const double detected = deck == 0 ? detectedBpmA : detectedBpmB;
        return safeRatio(target / juce::jmax(1.0, detected));
    }
    const double targetA = juce::jmax(1.0, std::isfinite(targetBpmA) ? targetBpmA : 120.0);
    const double targetB = juce::jmax(1.0, std::isfinite(targetBpmB) ? targetBpmB : 120.0);
    const double detectedA = juce::jmax(1.0, std::isfinite(detectedBpmA) ? detectedBpmA : 120.0);
    const double detectedB = juce::jmax(1.0, std::isfinite(detectedBpmB) ? detectedBpmB : 120.0);
    if (hasA && hasB) {
        const double proposedA = durationA * detectedA / targetA;
        const double proposedB = durationB * detectedB / targetB;
        double commonDuration = 0.5 * (proposedA + proposedB);
        const double minimumCommon = juce::jmax(durationA / 4.0, durationB / 4.0);
        const double maximumCommon = juce::jmin(durationA * 4.0, durationB * 4.0);
        if (minimumCommon <= maximumCommon)
            commonDuration = juce::jlimit(minimumCommon, maximumCommon, commonDuration);
        return safeRatio((deck == 0 ? durationA : durationB) / commonDuration);
    }
    const double duration = hasA ? durationA : durationB;
    const double target = hasA ? targetA : targetB;
    const double detected = hasA ? detectedA : detectedB;
    return safeRatio(target / detected);
}

struct BpmResult {
    double bpm = 0.0;
    float confidence = 0.0f;
    bool valid() const noexcept { return bpm >= 60.0 && bpm <= 200.0 && confidence > 0.0f; }
};
BpmResult detectBpm(const juce::AudioBuffer<float>& audio, double sampleRate);
}

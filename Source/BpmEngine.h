#pragma once
#include <JuceHeader.h>
namespace m1 {
// Apply the selected target tempo directly to each deck. Averaging the two
// proposed durations made the actual output BPM differ from the displayed BPM.
inline double alignedPlaybackRatio(int deck,
                                   double, double targetBpmA, double detectedBpmA,
                                   double, double targetBpmB, double detectedBpmB) noexcept {
    const double target = deck == 0 ? targetBpmA : targetBpmB;
    const double detected = deck == 0 ? detectedBpmA : detectedBpmB;
    const double safeTarget = std::isfinite(target) ? juce::jlimit(20.0, 400.0, target) : 120.0;
    const double safeDetected = std::isfinite(detected) ? juce::jlimit(20.0, 400.0, detected) : 120.0;
    return juce::jlimit(0.25, 4.0, safeTarget / juce::jmax(1.0, safeDetected));
}
struct BpmResult {
    double bpm = 0.0;
    float confidence = 0.0f;
    bool valid() const noexcept { return bpm >= 30.0 && bpm <= 240.0 && confidence > 0.0f; }
};
BpmResult detectBpm(const juce::AudioBuffer<float>& audio, double sampleRate);
}

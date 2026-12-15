#pragma once
#include <JuceHeader.h>
namespace m1 {
struct BpmResult {
    double bpm = 0.0;
    float confidence = 0.0f;
    bool valid() const noexcept { return bpm >= 60.0 && bpm <= 200.0 && confidence > 0.0f; }
};
BpmResult detectBpm(const juce::AudioBuffer<float>& audio, double sampleRate);
}

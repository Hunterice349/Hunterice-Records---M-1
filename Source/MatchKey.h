#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>

// Offline key analysis plus a real-time, duration-preserving pitch shifter.
// Analysis is intended to run on a worker thread; process() is audio-thread safe.
namespace m1 {
struct KeyResult {
    int tonic = -1;             // C=0 ... B=11; -1 means insufficient tonal evidence
    bool minor = false;
    float confidence = 0.0f;
    std::array<float,12> chroma{};
    juce::String name() const;
};

KeyResult detectKey(const juce::AudioBuffer<float>& audio, double sampleRate);
int findBestMatchShift(const KeyResult& source,const KeyResult& target) noexcept;

class PitchShifter {
public:
    void prepare(double sampleRate, int maximumBlockSize);
    void reset() noexcept;
    void setSemitones(float semitones) noexcept;
    void process(juce::AudioBuffer<float>& buffer, int numSamples = -1) noexcept;
private:
    static constexpr int ringSize = 8192;
    std::array<std::array<float, ringSize>, 2> delay{};
    std::array<int, 2> writePosition{{0,0}};
    std::array<float, 2> phase{{0.0f,0.5f}};
    float ratio = 1.0f;
    float targetRatio = 1.0f;
    float smoothingCoefficient = 0.0f;
    double sampleRate = 48000.0;
};
}

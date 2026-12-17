#include "BpmEngine.h"
#include "DurationAlignment.h"
#include "MatchKey.h"
#include "ScratchPlayback.h"
#include "signalsmith-stretch/signalsmith-stretch.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {
constexpr double sr = 48000.0;
int failures = 0;

void check(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << "\n";
    } else {
        std::cout << "PASS: " << message << "\n";
    }
}

juce::AudioBuffer<float> makeRhythm(double bpm, double seconds) {
    const int count = static_cast<int>(sr * seconds);
    juce::AudioBuffer<float> audio(1, count);
    audio.clear();
    auto* out = audio.getWritePointer(0);
    const double beat = 60.0 / bpm;

    for (int beatIndex = 0; beatIndex < static_cast<int>(seconds / beat); ++beatIndex) {
        const int start = static_cast<int>(std::lround(beatIndex * beat * sr));
        const double kickGain = beatIndex % 4 == 0 ? 1.0 : 0.65;
        const int length = std::min(static_cast<int>(0.12 * sr), count - start);
        for (int i = 0; i < length; ++i) {
            const double t = static_cast<double>(i) / sr;
            const double kick = kickGain * std::sin(juce::MathConstants<double>::twoPi * 55.0 * t)
                                * std::exp(-28.0 * t);
            const double snare = (beatIndex % 4 == 1 || beatIndex % 4 == 3)
                ? 0.35 * std::sin(juce::MathConstants<double>::twoPi * 180.0 * t) * std::exp(-35.0 * t)
                : 0.0;
            out[start + i] += static_cast<float>(kick + snare);
        }
    }

    for (double t = 0.0; t < seconds; t += beat * 0.5) {
        const int start = static_cast<int>(std::lround(t * sr));
        const int length = std::min(static_cast<int>(0.015 * sr), count - start);
        for (int i = 0; i < length; ++i) {
            const double local = static_cast<double>(i) / sr;
            out[start + i] += static_cast<float>(0.12 * std::sin(
                juce::MathConstants<double>::twoPi * 7000.0 * local) * std::exp(-180.0 * local));
        }
    }
    return audio;
}

juce::AudioBuffer<float> makeScale(const std::vector<std::pair<double, double>>& notes,
                                   double seconds) {
    const int count = static_cast<int>(sr * seconds);
    juce::AudioBuffer<float> audio(1, count);
    auto* out = audio.getWritePointer(0);
    for (int i = 0; i < count; ++i) {
        const double t = static_cast<double>(i) / sr;
        double sample = 0.0;
        for (const auto& note : notes) {
            sample += note.second * std::sin(juce::MathConstants<double>::twoPi * note.first * t);
            // Add a second harmonic to make the synthetic test tone less idealized.
            sample += (note.second * 0.5) * std::sin(
                juce::MathConstants<double>::twoPi * (note.first * 2.0) * t);
        }
        out[i] = static_cast<float>(sample / 8.0);
    }
    return audio;
}

void testSharedDurationAlignment() {
    const double ratioA = m1::alignedPlaybackRatio(0, 60.0, 120.0, 120.0,
                                                    90.0, 120.0, 120.0);
    const double ratioB = m1::alignedPlaybackRatio(1, 60.0, 120.0, 120.0,
                                                    90.0, 120.0, 120.0);
    check(std::abs(ratioA - 1.0) < 1.0e-9 && std::abs(ratioB - 1.0) < 1.0e-9,
          "Both decks use the selected common BPM instead of averaging durations");

    const double changedA = m1::alignedPlaybackRatio(0, 60.0, 150.0, 120.0,
                                                      90.0, 150.0, 120.0);
    const double changedB = m1::alignedPlaybackRatio(1, 60.0, 150.0, 120.0,
                                                      90.0, 150.0, 120.0);
    check(std::abs(changedA - 1.25) < 1.0e-9 && std::abs(changedB - 1.25) < 1.0e-9,
          "Changing the common target changes both real playback speeds equally");

    const double singleDeck = m1::alignedPlaybackRatio(0, 60.0, 180.0, 120.0,
                                                        0.0, 180.0, 120.0);
    check(std::abs(singleDeck - 1.5) < 1.0e-9,
          "Single-deck playback follows the selected target BPM");

    // Exercise the complete tempo-then-duration calculation, not just the
    // duration helper in isolation. Both decks must occupy one shared timeline.
    const double sourceA = 60.0, sourceB = 90.0;
    const double baseA = m1::alignedPlaybackRatio(0, sourceA, 150.0, 120.0,
                                                   sourceB, 150.0, 120.0);
    const double baseB = m1::alignedPlaybackRatio(1, sourceA, 150.0, 120.0,
                                                   sourceB, 150.0, 120.0);
    const double durationA = sourceA / baseA;
    const double durationB = sourceB / baseB;
    const auto stretchAB = m1::calculateDurationAlignment(
        durationA, durationB, m1::DurationAlignmentMode::PitchPreservingStretch);
    const double finalA = baseA * (durationA < durationB ? stretchAB.playbackScale : 1.0);
    const double finalB = baseB * (durationB < durationA ? stretchAB.playbackScale : 1.0);
    check(stretchAB.valid && std::abs(sourceA / finalA - sourceB / finalB) < 1.0e-9,
          "STRETCH aligns both full source durations after applying the shared target BPM");

    const auto stretchBA = m1::calculateDurationAlignment(
        durationB, durationA, m1::DurationAlignmentMode::PitchPreservingStretch);
    const double reverseA = baseA * (durationA < durationB ? stretchBA.playbackScale : 1.0);
    const double reverseB = baseB * (durationB < durationA ? stretchBA.playbackScale : 1.0);
    check(stretchBA.valid && std::abs(sourceA / reverseA - sourceB / reverseB) < 1.0e-9,
          "STRETCH keeps the common timeline when the shorter source is Deck B");

    const auto repeatAB = m1::calculateDurationAlignment(
        30.0, 60.0, m1::DurationAlignmentMode::RepeatShort);
    const auto repeatBA = m1::calculateDurationAlignment(
        60.0, 30.0, m1::DurationAlignmentMode::RepeatShort);
    check(repeatAB.valid && repeatAB.repeatCount == 2 &&
          std::abs(30.0 * repeatAB.repeatCount - 60.0) < 1.0e-9 &&
          repeatBA.valid && repeatBA.repeatCount == 2,
          "REPEAT fills the same timeline in either deck order without truncating the longer source");

    const double extremeA = m1::alignedPlaybackRatio(0, 1.0, 400.0, 20.0,
                                                      1000.0, 400.0, 20.0);
    const double extremeB = m1::alignedPlaybackRatio(1, 1.0, 400.0, 20.0,
                                                      1000.0, 400.0, 20.0);
    check(extremeA == 4.0 && extremeB == 4.0,
          "Extreme tempo ratios stay inside the pitch-shifter operating range");
}

void testDurationAlignmentModes() {
    const auto repeat = m1::calculateDurationAlignment(
        30.0, 60.0, m1::DurationAlignmentMode::RepeatShort);
    check(repeat.valid && repeat.repeatCount == 2 &&
          std::abs(repeat.playbackScale - 1.0) < 1.0e-9,
          "Repeat mode duplicates a source that is exactly half the longer duration");

    const auto stretch = m1::calculateDurationAlignment(
        30.0, 60.0, m1::DurationAlignmentMode::PitchPreservingStretch);
    check(stretch.valid && stretch.repeatCount == 1 &&
          std::abs(stretch.playbackScale - 0.5) < 1.0e-9,
          "Stretch mode fills the longer duration without repeating the source");

    const auto reverse = m1::calculateDurationAlignment(
        60.0, 30.0, m1::DurationAlignmentMode::RepeatShort);
    check(reverse.valid && reverse.repeatCount == 2,
          "Repeat mode selects the shorter deck regardless of A/B order");

    const auto nonInteger = m1::calculateDurationAlignment(
        25.0, 60.0, m1::DurationAlignmentMode::RepeatShort);
    check(nonInteger.valid && nonInteger.repeatCount == 3,
          "Repeat mode loops a shorter source across a non-integer shared timeline");
    const auto nonIntegerReverse = m1::calculateDurationAlignment(
        60.0, 25.0, m1::DurationAlignmentMode::RepeatShort);
    check(nonIntegerReverse.valid && nonIntegerReverse.repeatCount == 3,
          "Repeat mode aligns a non-integer duration ratio when Deck B is shorter");

    check(m1::shouldRepeatDeck(25.0, 60.0, 0) &&
          !m1::shouldRepeatDeck(25.0, 60.0, 1),
          "Only Deck A repeats when Deck A is shorter");
    check(!m1::shouldRepeatDeck(60.0, 25.0, 0) &&
          m1::shouldRepeatDeck(60.0, 25.0, 1),
          "Only Deck B repeats when Deck B is shorter");
    check(!m1::shouldRepeatDeck(60.0, 60.0, 0) &&
          !m1::shouldRepeatDeck(60.0, 60.0, 1),
          "Equal-duration decks do not enter auto-repeat");
    check(!m1::shouldRepeatDeck(0.0, 60.0, 0) &&
          !m1::shouldRepeatDeck(std::numeric_limits<double>::quiet_NaN(), 60.0, 0),
          "Invalid durations never enable auto-repeat");

    const auto tooWideStretch = m1::calculateDurationAlignment(
        10.0, 50.0, m1::DurationAlignmentMode::PitchPreservingStretch);
    check(!tooWideStretch.valid,
          "STRETCH rejects duration gaps beyond the supported 4:1 rate range");

    const double supportedStretch = m1::durationAlignedPlaybackRatio(
        0.5, 30.0, 60.0, 0, m1::DurationAlignmentMode::PitchPreservingStretch);
    check(std::abs(supportedStretch - 0.25) < 1.0e-9,
          "STRETCH applies a supported final playback rate at the renderer lower bound");

    const double unsupportedStretch = m1::durationAlignedPlaybackRatio(
        0.5, 10.0, 50.0, 0, m1::DurationAlignmentMode::PitchPreservingStretch);
    check(std::abs(unsupportedStretch - 0.5) < 1.0e-9,
          "STRETCH does not desynchronise the playhead when the renderer cannot reach the requested rate");

    const double stretchDeckB = m1::durationAlignedPlaybackRatio(
        1.0, 60.0, 30.0, 1, m1::DurationAlignmentMode::PitchPreservingStretch);
    const double unchangedLongerDeck = m1::durationAlignedPlaybackRatio(
        1.0, 60.0, 30.0, 0, m1::DurationAlignmentMode::PitchPreservingStretch);
    check(std::abs(stretchDeckB - 0.5) < 1.0e-9,
          "STRETCH applies the duration correction to Deck B when Deck B is shorter");
    check(std::abs(unchangedLongerDeck - 1.0) < 1.0e-9,
          "STRETCH leaves the longer deck at its common-BPM playback rate");

    const double repeatModeRate = m1::durationAlignedPlaybackRatio(
        1.25, 30.0, 60.0, 0, m1::DurationAlignmentMode::RepeatShort);
    check(std::abs(repeatModeRate - 1.25) < 1.0e-9,
          "REPEAT never applies the STRETCH playback-rate correction");
    const double invalidBaseRate = m1::durationAlignedPlaybackRatio(
        std::numeric_limits<double>::quiet_NaN(), 30.0, 60.0, 0,
        m1::DurationAlignmentMode::PitchPreservingStretch);
    check(std::abs(invalidBaseRate - 1.0) < 1.0e-9,
          "Duration playback guard replaces a non-finite base rate with unity");

    const auto invalid = m1::calculateDurationAlignment(
        0.0, 60.0, m1::DurationAlignmentMode::PitchPreservingStretch);
    check(!invalid.valid,
          "Duration alignment rejects zero-length sources");
}

void testBpm() {
    const std::vector<double> tempos{30.0, 40.0, 50.0, 55.0, 60.0, 75.0, 90.0, 100.0, 120.0, 128.0, 140.0, 160.0, 200.0, 220.0, 240.0};
    for (double expected : tempos) {
        auto audio = makeRhythm(expected, 30.0);
        const auto result = m1::detectBpm(audio, sr);
        std::cout << "INFO: BPM expected=" << expected << " detected=" << result.bpm << " confidence=" << result.confidence << "\\n";
        check(result.valid() && std::abs(result.bpm - expected) <= expected * 0.02,
              "BPM " + std::to_string(static_cast<int>(expected)) + " within 2% (30s)");
    }

    // BPM analysis must remain stable for stereo files with opposite polarity.
    auto stereoSource = makeRhythm(128.0, 30.0);
    juce::AudioBuffer<float> antiPhaseStereo(2, stereoSource.getNumSamples());
    antiPhaseStereo.copyFrom(0, 0, stereoSource, 0, 0, stereoSource.getNumSamples());
    antiPhaseStereo.copyFrom(1, 0, stereoSource, 0, 0, stereoSource.getNumSamples());
    antiPhaseStereo.applyGain(1, 0, antiPhaseStereo.getNumSamples(), -1.0f);
    const auto stereoResult = m1::detectBpm(antiPhaseStereo, sr);
    check(stereoResult.valid() && std::abs(stereoResult.bpm - 128.0) <= 128.0 * 0.02,
          "BPM remains correct for opposite-polarity stereo audio");

    auto fastAudio = makeRhythm(180.0, 120.0);
    const auto fastResult = m1::detectBpm(fastAudio, sr);
    std::cout << "INFO: BPM expected=180 detected=" << fastResult.bpm << " confidence=" << fastResult.confidence << "\\n";
    check(fastResult.valid() && std::abs(fastResult.bpm - 180.0) <= 180.0 * 0.02,
          "BPM 180 within 2% (120s; resolves short-clip subharmonic ambiguity)");

    juce::AudioBuffer<float> silence(1, static_cast<int>(sr * 5.0));
    silence.clear();
    check(!m1::detectBpm(silence, sr).valid(), "silence rejected by BPM detector");

    juce::AudioBuffer<float> tooShort(1, 128);
    tooShort.clear();
    check(!m1::detectBpm(tooShort, sr).valid(), "very short audio rejected by BPM detector");
}


void testBpmRejectsNonFiniteSamples() {
    auto damaged = makeRhythm(128.0, 30.0);
    const int count = damaged.getNumSamples();
    const float invalidValues[] = {
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()
    };
    for (int i = 0; i < 3; ++i) {
        const int position = (i + 1) * count / 4;
        damaged.setSample(0, position, invalidValues[i]);
    }
    const auto result = m1::detectBpm(damaged, sr);
    check(result.valid() && std::abs(result.bpm - 128.0) <= 128.0 * 0.02,
          "BPM detector remains stable when imported audio contains NaN and infinity samples");

    juce::AudioBuffer<float> invalidOnly(1, static_cast<int>(sr * 5.0));
    for (int i = 0; i < invalidOnly.getNumSamples(); ++i)
        invalidOnly.setSample(0, i, std::numeric_limits<float>::quiet_NaN());
    check(!m1::detectBpm(invalidOnly, sr).valid(),
          "BPM detector rejects audio containing only non-finite samples");
}

void testMatchKey() {
    const double c4 = 261.625565;
    const double d4 = 293.664768;
    const double e4 = 329.627557;
    const double f4 = 349.228231;
    const double g4 = 391.995436;
    const double a4 = 440.0;
    const double b4 = 493.883301;
    const std::vector<std::pair<double, double>> cMajor{
        {c4, 1.0}, {d4, 0.45}, {e4, 0.8}, {f4, 0.55},
        {g4, 0.9}, {a4, 0.5}, {b4, 0.4}
    };
    const std::vector<std::pair<double, double>> dMajor{
        {d4, 1.0}, {e4, 0.45}, {d4 * std::pow(2.0, 4.0 / 12.0), 0.8}, // F#4: four semitones above D4,
        {391.995436, 0.55}, {440.0, 0.9}, {493.883301, 0.5}, {554.365262, 0.4}
    };
    auto cAudio = makeScale(cMajor, 8.0);
    auto dAudio = makeScale(dMajor, 8.0);
    const auto cKey = m1::detectKey(cAudio, sr);
    const auto dKey = m1::detectKey(dAudio, sr);

    // Opposite-polarity stereo channels must not cancel during key analysis.
    juce::AudioBuffer<float> antiPhaseStereo(2, cAudio.getNumSamples());
    antiPhaseStereo.copyFrom(0, 0, cAudio, 0, 0, cAudio.getNumSamples());
    antiPhaseStereo.copyFrom(1, 0, cAudio, 0, 0, cAudio.getNumSamples());
    antiPhaseStereo.applyGain(1, 0, antiPhaseStereo.getNumSamples(), -1.0f);
    const auto antiPhaseKey = m1::detectKey(antiPhaseStereo, sr);
    check(antiPhaseKey.tonic == cKey.tonic && antiPhaseKey.minor == cKey.minor,
          "Match Key remains correct for opposite-polarity stereo channels");
    std::cout << "INFO: key C signal=" << cKey.name() << " confidence=" << cKey.confidence << " chroma="; for (float v : cKey.chroma) std::cout << v << ","; std::cout << "\\n";
    std::cout << "INFO: key D signal=" << dKey.name() << " confidence=" << dKey.confidence << " chroma="; for (float v : dKey.chroma) std::cout << v << ","; std::cout << "\\n";
    check(cKey.tonic >= 0, "C-major scale produces a key estimate");
    check(dKey.tonic >= 0, "D-major scale produces a key estimate");
    if (cKey.tonic >= 0 && dKey.tonic >= 0) {
        check(cKey.tonic == 0 && !cKey.minor, "C-major scale classified as C major");
        check(dKey.tonic == 2 && !dKey.minor, "D-major scale classified as D major");
        check(m1::findBestMatchShift(cKey, dKey) == 2, "Match Key chooses +2 semitones from C to D");
    }

    // Every valid tonic pair must align exactly, regardless of chroma-profile
    // similarity. The selected deck's detected tonic is the contract of MK.
    bool allTonicsAlign = true;
    for (int sourceTonic = 0; sourceTonic < 12; ++sourceTonic) {
        for (int targetTonic = 0; targetTonic < 12; ++targetTonic) {
            m1::KeyResult source, target;
            source.tonic = sourceTonic;
            target.tonic = targetTonic;
            int expected = (targetTonic - sourceTonic + 12) % 12;
            if (expected > 6) expected -= 12;
            const int shift = m1::findBestMatchShift(source, target);
            if ((sourceTonic + shift + 12) % 12 != targetTonic ||
                shift != expected)
                allTonicsAlign = false;
        }
    }
    check(allTonicsAlign, "Match Key aligns every valid tonic pair by the shortest semitone shift");

    juce::AudioBuffer<float> silence(1, static_cast<int>(sr * 5.0));
    silence.clear();
    check(m1::detectKey(silence, sr).tonic == -1, "silence rejected by key detector");
}
}



void testPitchShifterRejectsNonFiniteControls() {
    m1::PitchShifter shifter;
    shifter.prepare(std::numeric_limits<double>::quiet_NaN(), 256);
    juce::AudioBuffer<float> audio(1, 256);
    for (int i = 0; i < audio.getNumSamples(); ++i)
        audio.setSample(0, i, 0.25f * std::sin(
            juce::MathConstants<float>::twoPi * 440.0f *
            static_cast<float>(i) / static_cast<float>(sr)));
    const auto original = audio;

    shifter.setSemitones(std::numeric_limits<float>::quiet_NaN());
    shifter.process(audio, audio.getNumSamples());
    bool finite = true;
    float maximumError = 0.0f;
    for (int i = 0; i < audio.getNumSamples(); ++i) {
        const float value = audio.getSample(0, i);
        finite = finite && std::isfinite(value);
        maximumError = juce::jmax(maximumError, std::abs(value - original.getSample(0, i)));
    }
    check(finite, "Pitch shifter rejects NaN sample-rate/control values");
    check(maximumError < 1.0e-7f, "Invalid pitch control safely falls back to transparent unity");

    shifter.setSemitones(std::numeric_limits<float>::infinity());
    shifter.process(audio, audio.getNumSamples());
    finite = true;
    for (int i = 0; i < audio.getNumSamples(); ++i)
        finite = finite && std::isfinite(audio.getSample(0, i));
    check(finite, "Pitch shifter rejects infinite automation values");
}

void testPitchShifterScratchTransition() {
    m1::PitchShifter shifter;
    shifter.prepare(sr, 8192);
    juce::AudioBuffer<float> history(2, 8192);
    for (int i = 0; i < history.getNumSamples(); ++i) {
        const float sample = 0.4f * std::sin(
            juce::MathConstants<float>::twoPi * 440.0f * static_cast<float>(i) / static_cast<float>(sr));
        history.setSample(0, i, sample);
        history.setSample(1, i, sample);
    }
    const auto original = history;
    shifter.setSemitones(0.0f);
    shifter.process(history, history.getNumSamples());

    float bypassError = 0.0f;
    for (int i = 0; i < history.getNumSamples(); ++i)
        bypassError = juce::jmax(bypassError, std::abs(history.getSample(0, i) - original.getSample(0, i)));
    check(bypassError < 1.0e-7f, "Pitch shifter unity bypass remains transparent");

    juce::AudioBuffer<float> shifted(2, 1024);
    shifted.clear();
    shifter.setSemitones(7.0f);
    shifter.process(shifted, shifted.getNumSamples());
    double energy = 0.0;
    bool finiteOutput = true;
    for (int i = 0; i < shifted.getNumSamples(); ++i) {
        const float sample = shifted.getSample(0, i);
        energy += static_cast<double>(sample) * sample;
        finiteOutput = finiteOutput && std::isfinite(sample);
    }
    check(finiteOutput, "Pitch shifter transition output remains finite");
    check(energy > 0.01, "Pitch shifter resumes from recent unity-bypass audio instead of stale silence");
}

double estimatePositiveCrossingFrequency(const juce::AudioBuffer<float>& audio,
                                          int channel, int startSample, int endSample) {
    if (channel < 0 || channel >= audio.getNumChannels() ||
        startSample < 1 || endSample > audio.getNumSamples() || endSample <= startSample)
        return 0.0;
    int crossings = 0;
    double firstCrossing = 0.0;
    double lastCrossing = 0.0;
    for (int i = startSample; i < endSample; ++i) {
        const float previous = audio.getSample(channel, i - 1);
        const float current = audio.getSample(channel, i);
        if (previous <= 0.0f && current > 0.0f) {
            const double fraction = static_cast<double>(-previous) /
                static_cast<double>(current - previous);
            const double position = static_cast<double>(i - 1) + fraction;
            if (crossings == 0) firstCrossing = position;
            lastCrossing = position;
            ++crossings;
        }
    }
    if (crossings < 2) return 0.0;
    return static_cast<double>(crossings - 1) * sr / (lastCrossing - firstCrossing);
}

void testPitchShifterFrequencyAccuracy() {
    constexpr double inputFrequency = 440.0;
    constexpr int sampleCount = static_cast<int>(sr * 3.0);
    constexpr int blockSize = 512;
    // Cover octave extremes and musical intervals between them. The
    // shifter must track the requested ratio rather than only passing at
    // octave settings where a faulty modulation rate can be less apparent.
    const std::array<std::pair<float, double>, 8> shifts{{
        {1.0f,  inputFrequency * std::pow(2.0,  1.0 / 12.0)},
        {-1.0f, inputFrequency * std::pow(2.0, -1.0 / 12.0)},
        {3.0f,  inputFrequency * std::pow(2.0,  3.0 / 12.0)},
        {-3.0f, inputFrequency * std::pow(2.0, -3.0 / 12.0)},
        {7.0f,  inputFrequency * std::pow(2.0,  7.0 / 12.0)},
        {-7.0f, inputFrequency * std::pow(2.0, -7.0 / 12.0)},
        {12.0f, 880.0},
        {-12.0f, 220.0}
    }};

    for (const auto& test : shifts) {
        m1::PitchShifter shifter;
        shifter.prepare(sr, blockSize);
        shifter.setSemitones(test.first);

        juce::AudioBuffer<float> audio(2, sampleCount);
        for (int i = 0; i < sampleCount; ++i) {
            const float sample = 0.35f * std::sin(
                juce::MathConstants<float>::twoPi * static_cast<float>(inputFrequency) *
                static_cast<float>(i) / static_cast<float>(sr));
            audio.setSample(0, i, sample);
            audio.setSample(1, i, -sample);
        }

        // process() receives one JUCE audio block at a time; it always starts
        // at sample zero of the supplied buffer. Use a real block buffer here
        // rather than repeatedly processing the first 512 samples of the
        // full-track buffer (which would leave the analysed tail unshifted).
        juce::AudioBuffer<float> block(2, blockSize);
        for (int start = 0; start < sampleCount; start += blockSize) {
            const int count = juce::jmin(blockSize, sampleCount - start);
            block.copyFrom(0, 0, audio, 0, start, count);
            block.copyFrom(1, 0, audio, 1, start, count);
            shifter.process(block, count);
            audio.copyFrom(0, start, block, 0, 0, count);
            audio.copyFrom(1, start, block, 1, 0, count);
        }

        const int analysisStart = static_cast<int>(sr * 0.6);
        const int analysisEnd = static_cast<int>(sr * 2.8);
        const double leftFrequency = estimatePositiveCrossingFrequency(audio, 0, analysisStart, analysisEnd);
        const double rightFrequency = estimatePositiveCrossingFrequency(audio, 1, analysisStart, analysisEnd);
        const double tolerance = test.second * 0.04;
        std::cout << "INFO: Pitch shift " << test.first << " semitones, expected="
                  << test.second << "Hz, left=" << leftFrequency
                  << "Hz, right=" << rightFrequency << "Hz\\n";
        check(std::abs(leftFrequency - test.second) <= tolerance,
              "Pitch shifter frequency accuracy for " + std::to_string(static_cast<int>(test.first)) +
              " semitones (left channel)");
        check(std::abs(rightFrequency - test.second) <= tolerance,
              "Pitch shifter frequency accuracy for " + std::to_string(static_cast<int>(test.first)) +
              " semitones (right channel)");
    }
}


void testMatchKeyPitchIsIndependentOfBpmSpeed() {
    constexpr double baseFrequency = 440.0;
    constexpr float matchShift = 3.0f;
    constexpr int sampleCount = static_cast<int>(sr * 3.0);
    constexpr int blockSize = 512;
    const std::array<double, 5> playbackSpeeds{{0.5, 0.8, 1.0, 1.25, 2.0}};
    const double expectedFrequency = baseFrequency * std::pow(2.0, matchShift / 12.0);

    for (const double speed : playbackSpeeds) {
        m1::PitchShifter shifter;
        shifter.prepare(sr, blockSize);
        const float compensation = matchShift -
            static_cast<float>(12.0 * std::log2(speed));
        shifter.setSemitones(compensation);

        juce::AudioBuffer<float> audio(2, sampleCount);
        const double playbackFrequency = baseFrequency * speed;
        for (int i = 0; i < sampleCount; ++i) {
            const float sample = 0.35f * std::sin(
                juce::MathConstants<float>::twoPi *
                static_cast<float>(playbackFrequency) *
                static_cast<float>(i) / static_cast<float>(sr));
            audio.setSample(0, i, sample);
            audio.setSample(1, i, -sample);
        }

        juce::AudioBuffer<float> block(2, blockSize);
        for (int start = 0; start < sampleCount; start += blockSize) {
            const int count = juce::jmin(blockSize, sampleCount - start);
            block.copyFrom(0, 0, audio, 0, start, count);
            block.copyFrom(1, 0, audio, 1, start, count);
            shifter.process(block, count);
            audio.copyFrom(0, start, block, 0, 0, count);
            audio.copyFrom(1, start, block, 1, 0, count);
        }

        const double measured = estimatePositiveCrossingFrequency(
            audio, 0, static_cast<int>(sr * 0.6), static_cast<int>(sr * 2.8));
        const double tolerance = expectedFrequency * 0.04;
        std::cout << "INFO: Match Key BPM independence speed=" << speed
                  << ", expected=" << expectedFrequency
                  << "Hz, measured=" << measured << "Hz\\n";
        check(std::abs(measured - expectedFrequency) <= tolerance,
              "Match Key pitch remains constant when BPM playback speed changes");
    }
}


void testSignalsmithQualityPitchEngine() {
    constexpr int blockSize = 512;
    constexpr int totalSamples = static_cast<int>(sr * 4.0);
    const std::array<float, 3> shifts{{7.0f, -7.0f, -14.6f}};
    for (const float semitones : shifts) {
        signalsmith::stretch::SignalsmithStretch<float> shifter(0x4d31);
        shifter.presetCheaper(2, static_cast<float>(sr), true);
        shifter.setTransposeSemitones(semitones);

        std::array<std::vector<float>, 2> input{
            std::vector<float>(blockSize), std::vector<float>(blockSize)};
        std::array<std::vector<float>, 2> output{
            std::vector<float>(blockSize), std::vector<float>(blockSize)};
        std::array<const float*, 2> inputPointers{};
        std::array<float*, 2> outputPointers{};
        juce::AudioBuffer<float> rendered(2, totalSamples);

        for (int start = 0; start < totalSamples; start += blockSize) {
            const int count = juce::jmin(blockSize, totalSamples - start);
            for (int i = 0; i < count; ++i) {
                const float sample = 0.3f * std::sin(
                    juce::MathConstants<float>::twoPi * 440.0f *
                    static_cast<float>(start + i) / static_cast<float>(sr));
                input[0][static_cast<size_t>(i)] = sample;
                input[1][static_cast<size_t>(i)] = -sample;
            }
            inputPointers = {{input[0].data(), input[1].data()}};
            outputPointers = {{output[0].data(), output[1].data()}};
            shifter.process(inputPointers, count, outputPointers, count);
            for (int i = 0; i < count; ++i) {
                rendered.setSample(0, start + i, output[0][static_cast<size_t>(i)]);
                rendered.setSample(1, start + i, output[1][static_cast<size_t>(i)]);
            }
        }

        bool finite = true;
        float peak = 0.0f;
        double stereoDot = 0.0;
        double leftEnergy = 0.0;
        double rightEnergy = 0.0;
        for (int i = 0; i < totalSamples; ++i) {
            const float left = rendered.getSample(0, i);
            const float right = rendered.getSample(1, i);
            finite = finite && std::isfinite(left) && std::isfinite(right);
            peak = juce::jmax(peak, std::abs(left), std::abs(right));
            stereoDot += static_cast<double>(left) * right;
            leftEnergy += static_cast<double>(left) * left;
            rightEnergy += static_cast<double>(right) * right;
        }
        // Signalsmith uses a phase-vocoder style process, so independently
        // analysed channels are not expected to remain sample-identical.
        // Check the musically relevant stereo relationship (anti-phase
        // correlation) rather than requiring bit-exact polarity at every
        // sample, which is not a valid quality criterion for this engine.
        const double stereoCorrelation = (leftEnergy > 0.0 && rightEnergy > 0.0)
            ? -stereoDot / std::sqrt(leftEnergy * rightEnergy) : 0.0;
        check(finite, "Signalsmith output remains finite at " +
                      std::to_string(static_cast<int>(semitones * 10.0f) / 10) + " semitones");
        check(peak < 2.0f, "Signalsmith output remains bounded at extreme pitch compensation");
        check(stereoCorrelation > 0.95,
              "Signalsmith preserves stereo anti-phase correlation");

        const int analysisStart = static_cast<int>(sr * 1.0);
        const int analysisEnd = static_cast<int>(sr * 3.5);
        const double expected = 440.0 * std::pow(2.0, static_cast<double>(semitones) / 12.0);
        const double measured = estimatePositiveCrossingFrequency(
            rendered, 0, analysisStart, analysisEnd);
        std::cout << "INFO: Signalsmith shift=" << semitones
                  << " expected=" << expected << "Hz measured=" << measured << "Hz\n";
        check(measured > 0.0 && std::abs(measured - expected) <= expected * 0.04,
              "Signalsmith pitch accuracy at " +
              std::to_string(static_cast<int>(semitones * 10.0f) / 10) + " semitones");
    }
}

void testPitchShifterStereoImageCoherence() {
    constexpr int blockSize = 512;
    constexpr int totalSamples = static_cast<int>(sr * 2.0);
    for (const float rightPolarity : {1.0f, -1.0f}) {
        m1::PitchShifter shifter;
        shifter.prepare(sr, blockSize);
        shifter.setSemitones(7.0f);
        juce::AudioBuffer<float> block(2, blockSize);
        float maximumChannelError = 0.0f;
        int sampleIndex = 0;
        while (sampleIndex < totalSamples) {
            const int count = juce::jmin(blockSize, totalSamples - sampleIndex);
            for (int i = 0; i < count; ++i) {
                const float sample = 0.3f * std::sin(
                    juce::MathConstants<float>::twoPi * 440.0f *
                    static_cast<float>(sampleIndex + i) / static_cast<float>(sr));
                block.setSample(0, i, sample);
                block.setSample(1, i, sample * rightPolarity);
            }
            shifter.process(block, count);
            for (int i = 0; i < count; ++i) {
                const float expectedRight = block.getSample(0, i) * rightPolarity;
                maximumChannelError = juce::jmax(
                    maximumChannelError, std::abs(block.getSample(1, i) - expectedRight));
            }
            sampleIndex += count;
        }
        check(maximumChannelError < 1.0e-6f,
              rightPolarity > 0.0f
                  ? "Pitch shifting preserves identical left/right stereo content"
                  : "Pitch shifting preserves opposite-polarity stereo content");
    }
}

void testPitchShifterTransitionClickSafety() {
    constexpr int blockSize = 256;
    constexpr int totalBlocks = 240;
    constexpr int transitionBlock = 120;
    m1::PitchShifter shifter;
    shifter.prepare(sr, blockSize);
    juce::AudioBuffer<float> block(2, blockSize);
    float previousLeft = 0.0f;
    float previousRight = 0.0f;
    float largestTransitionStep = 0.0f;
    float largestSteadyStep = 0.0f;
    int sampleIndex = 0;

    for (int b = 0; b < totalBlocks; ++b) {
        if (b == 0) shifter.setSemitones(7.0f);
        if (b == transitionBlock) shifter.setSemitones(-7.0f);
        if (b == transitionBlock + 60) shifter.setSemitones(0.0f);

        for (int i = 0; i < blockSize; ++i, ++sampleIndex) {
            const float sample = 0.3f * std::sin(
                juce::MathConstants<float>::twoPi * 440.0f *
                static_cast<float>(sampleIndex) / static_cast<float>(sr));
            block.setSample(0, i, sample);
            block.setSample(1, i, -sample);
        }
        shifter.process(block, blockSize);
        for (int i = 0; i < blockSize; ++i) {
            const float left = block.getSample(0, i);
            const float right = block.getSample(1, i);
            const float leftStep = std::abs(left - previousLeft);
            const float rightStep = std::abs(right - previousRight);
            const bool nearTransition =
                b <= 2 ||
                (b >= transitionBlock - 2 && b <= transitionBlock + 2) ||
                (b >= transitionBlock + 58 && b <= transitionBlock + 62);
            if (nearTransition)
                largestTransitionStep = juce::jmax(largestTransitionStep, leftStep, rightStep);
            else
                largestSteadyStep = juce::jmax(largestSteadyStep, leftStep, rightStep);
            previousLeft = left;
            previousRight = right;
        }
    }

    std::cout << "INFO: Pitch transition max step=" << largestTransitionStep
              << " steady max step=" << largestSteadyStep << "\\n";
    check(std::isfinite(largestTransitionStep),
          "Pitch shifter parameter transitions remain finite");
    check(largestTransitionStep < 0.25f,
          "Pitch shifter parameter transitions avoid large discontinuities");
    check(largestTransitionStep <= largestSteadyStep * 4.0f + 0.08f,
          "Pitch shifter transition steps remain close to steady-state steps");
}

void testDeckTransitionFadeIn() {
    juce::SmoothedValue<float> fade;
    fade.reset(sr, 0.008);
    fade.setCurrentAndTargetValue(1.0f);
    m1::scratch::beginFadeIn(fade);
    float previous = 0.0f;
    bool monotonic = true;
    bool finite = true;
    for (int i = 0; i < static_cast<int>(sr * 0.008); ++i) {
        const float value = fade.getNextValue();
        finite = finite && std::isfinite(value) && value >= 0.0f && value <= 1.0f;
        monotonic = monotonic && value >= previous;
        previous = value;
    }
    check(finite, "Deck transition fade remains finite and bounded");
    check(monotonic, "Deck transition fade rises monotonically without a step");
    check(std::abs(fade.getCurrentValue() - 1.0f) < 1.0e-6f,
          "Deck transition fade reaches unity after its configured duration");
    m1::scratch::beginFadeIn(fade);
    check(fade.getCurrentValue() == 0.0f,
          "A new deck transition restarts its fade from silence");
}

void testSeekOffsetReanchoring() {
    constexpr double sourcePosition = 37.25;
    constexpr double anchorTime = 12.5;
    constexpr double oldRatio = 1.25;
    constexpr double newRatio = 0.8;
    const double oldOffset = m1::scratch::seekOffsetForPosition(
        sourcePosition, anchorTime, oldRatio);
    const double recoveredBefore = anchorTime * oldRatio + oldOffset;
    const double newOffset = m1::scratch::seekOffsetForPosition(
        recoveredBefore, anchorTime, newRatio);
    const double recoveredAfter = anchorTime * newRatio + newOffset;
    check(std::abs(recoveredBefore - sourcePosition) < 1.0e-12,
          "Seek offset reconstructs the original source position");
    check(std::abs(recoveredAfter - sourcePosition) < 1.0e-12,
          "Changing BPM ratio preserves the deck source position");
    check(m1::scratch::seekOffsetForPosition(
              std::numeric_limits<double>::quiet_NaN(), anchorTime, newRatio) == 0.0,
          "Seek offset rejects a non-finite source position");
    check(m1::scratch::seekOffsetForPosition(
              sourcePosition, anchorTime, 0.0) == 0.0,
          "Seek offset rejects a non-positive playback ratio");
}

void testTransportDiscontinuityDetection() {
    constexpr double tolerance = 0.05;
    check(!m1::scratch::isTransportDiscontinuity(1.0, 1.0, tolerance),
          "Transport clock remains continuous at an exact block boundary");
    check(!m1::scratch::isTransportDiscontinuity(1.02, 1.0, tolerance),
          "Small host transport jitter stays within tolerance");
    check(m1::scratch::isTransportDiscontinuity(4.0, 1.0, tolerance),
          "Forward host seek is detected as a transport discontinuity");
    check(m1::scratch::isTransportDiscontinuity(0.25, 1.0, tolerance),
          "Backward host seek or loop wrap is detected as a transport discontinuity");
    check(m1::scratch::isTransportDiscontinuity(
              std::numeric_limits<double>::quiet_NaN(), 1.0, tolerance),
          "Invalid current transport time forces safe discontinuity handling");
    check(m1::scratch::isTransportDiscontinuity(
              1.0, std::numeric_limits<double>::infinity(), tolerance),
          "Invalid expected transport time forces safe discontinuity handling");
    check(m1::scratch::isTransportDiscontinuity(1.0, 1.0, -1.0),
          "Invalid negative transport tolerance forces safe discontinuity handling");
}

void testTransportTimestampSanitization() {
    check(m1::scratch::sanitizeTransportTime(12.5, 4.0) == 12.5,
          "Finite host transport timestamp is preserved");
    check(m1::scratch::sanitizeTransportTime(std::numeric_limits<double>::quiet_NaN(), 4.0) == 4.0,
          "NaN host timestamp falls back to the last valid transport time");
    check(m1::scratch::sanitizeTransportTime(std::numeric_limits<double>::infinity(), 4.0) == 4.0,
          "Infinite host timestamp falls back to the last valid transport time");
    check(m1::scratch::sanitizeTransportTime(std::numeric_limits<double>::quiet_NaN(),
                                             std::numeric_limits<double>::infinity()) == 0.0,
          "Invalid host timestamp and fallback reset safely to zero");
}


void testScratchInputSanitization() {
    check(m1::scratch::clampScratchPosition(2.0, 10.0, sr) == 2.0,
          "Scratch keeps valid gesture positions");
    check(m1::scratch::clampScratchPosition(-2.0, 10.0, sr) == 0.0,
          "Scratch clamps positions below the track start");
    check(m1::scratch::clampScratchPosition(std::numeric_limits<double>::quiet_NaN(), 10.0, sr) == 0.0,
          "Scratch rejects NaN gesture positions");
    check(m1::scratch::clampScratchPosition(2.0, std::numeric_limits<double>::infinity(), sr) == 0.0,
          "Scratch rejects invalid track durations");
    check(m1::scratch::sanitizeScratchVelocity(2.0, 2.0) == 4.0,
          "Scratch preserves valid gesture velocity and sensitivity");
    check(m1::scratch::sanitizeScratchVelocity(std::numeric_limits<double>::infinity(), 1.0) == 0.0,
          "Scratch rejects infinite gesture velocity");
    check(m1::scratch::sanitizeScratchVelocity(2.0, std::numeric_limits<double>::quiet_NaN()) == 0.0,
          "Scratch rejects invalid sensitivity");
    check(m1::scratch::sanitizeScratchVelocity(10.0, 2.0) == 6.0,
          "Scratch velocity remains within its supported range");
}

void testScratchBoundaryPlayback() {
    constexpr double duration = 1.0;
    const double lastValid = duration - 1.0 / sr;

    check(m1::scratch::clampScratchSamplePosition(-0.5, 8) == 0.0,
          "Non-loop scratch sample positions clamp at the beginning");
    check(m1::scratch::clampScratchSamplePosition(9.0, 8) == 7.0,
          "Non-loop scratch sample positions clamp at the end");

    check(std::abs(m1::scratch::advanceScratchPosition(
              0.1, -2.0, 0.1, duration, sr, false)) < 1.0e-12,
          "Reverse scratch stops at the beginning when looping is disabled");
    check(std::abs(m1::scratch::advanceScratchPosition(
              0.95, 2.0, 0.1, duration, sr, false) - lastValid) < 1.0e-12,
          "Forward scratch stops at the end when looping is disabled");
    check(std::abs(m1::scratch::advanceScratchPosition(
              0.1, -2.0, 0.1, duration, sr, true) - 0.9) < 1.0e-12,
          "Reverse scratch wraps across the beginning when looping is enabled");
    check(std::abs(m1::scratch::advanceScratchPosition(
              0.95, 2.0, 0.1, duration, sr, true) - 0.15) < 1.0e-12,
          "Forward scratch wraps across the end when looping is enabled");
    check(m1::scratch::advanceScratchPosition(
              0.5, 1.0, std::numeric_limits<double>::quiet_NaN(),
              duration, sr, false) == 0.0,
          "Scratch advancement rejects non-finite block durations");
}

void testScratchReversePlayback() {
    juce::AudioBuffer<float> ramp(1, 4);
    for (int i = 0; i < 4; ++i)
        ramp.setSample(0, i, static_cast<float>(i));

    check(std::abs(m1::scratch::readWrappedSample(ramp, 0, 2.0) - 2.0f) < 1.0e-6f,
          "Scratch forward sample read");
    check(std::abs(m1::scratch::readWrappedSample(ramp, 0, -1.0) - 3.0f) < 1.0e-6f,
          "Scratch reverse playback reads the preceding sample");
    check(std::abs(m1::scratch::readWrappedSample(ramp, 0, -0.5) - 1.5f) < 1.0e-6f,
          "Scratch reverse interpolation crosses the start boundary smoothly");
    check(std::abs(m1::scratch::readWrappedSample(ramp, 0, 3.5) - 1.5f) < 1.0e-6f,
          "Scratch forward interpolation crosses the end boundary smoothly");
    check(std::abs(m1::scratch::readWrappedSample(ramp, 0, -5.0) - 3.0f) < 1.0e-6f,
          "Scratch reverse position wraps over multiple samples");
    check(std::abs(m1::scratch::readWrappedSample(ramp, 0, std::numeric_limits<double>::quiet_NaN())) < 1.0e-7f,
          "Scratch rejects non-finite sample positions");
}

void testScratchCubicInterpolation() {
    juce::AudioBuffer<float> ramp(1, 8);
    for (int i = 0; i < ramp.getNumSamples(); ++i)
        ramp.setSample(0, i, static_cast<float>(i) * 0.25f);

    check(std::abs(m1::scratch::readCubicSample(ramp, 0, 3.25, false) - 0.8125f) < 1.0e-5f,
          "Scratch cubic interpolation preserves a linear waveform between samples");
    check(std::abs(m1::scratch::readCubicSample(ramp, 0, 4.0, false) - 1.0f) < 1.0e-6f,
          "Scratch cubic interpolation returns exact source samples");
    check(m1::scratch::readCubicSample(ramp, 0, -0.25, false) == 0.0f,
          "Non-looping scratch cubic reads remain silent before the source");
    check(std::abs(m1::scratch::readCubicSample(ramp, 0, -0.5, true) -
                   m1::scratch::readCubicSample(ramp, 0, 7.5, true)) < 1.0e-6f,
          "Cubic scratch interpolation wraps consistently in reverse");
    check(std::abs(m1::scratch::readCubicSample(ramp, 0, 7.5, true)) <= 1.75f,
          "Cubic scratch interpolation remains bounded at the loop seam");
    check(m1::scratch::readCubicSample(ramp, 0,
              std::numeric_limits<double>::quiet_NaN(), true) == 0.0f,
          "Cubic scratch interpolation rejects non-finite positions");

    juce::AudioBuffer<float> constant(1, 16);
    constant.clear();
    for (int i = 0; i < constant.getNumSamples(); ++i)
        constant.setSample(0, i, 0.375f);
    bool stable = true;
    for (double position = 0.0; position < 16.0; position += 0.125)
        stable = stable && std::abs(m1::scratch::readCubicSample(constant, 0, position, true) - 0.375f) < 1.0e-6f;
    check(stable, "Cubic scratch interpolation preserves DC without modulation");
}

void testBpmBoundaries() {
    const std::vector<double> boundaryTempos{30.0, 40.0, 50.0, 62.0, 65.0, 100.0, 175.0, 220.0, 240.0};
    for (double expected : boundaryTempos) {
        auto audio = makeRhythm(expected, 30.0);
        const auto result = m1::detectBpm(audio, sr);
        std::cout << "INFO: Boundary BPM expected=" << expected
                  << " detected=" << result.bpm << "\\n";
        check(result.valid() && std::abs(result.bpm - expected) <= expected * 0.02,
              "Boundary BPM " + std::to_string(static_cast<int>(expected)) + " within 2%");
    }
}


void testPitchShifterNonFiniteInputAndBlockStress() {
    const std::array<int, 7> blockSizes{{1, 17, 64, 127, 256, 512, 1024}};
    const std::array<float, 5> shifts{{0.0f, 7.0f, -7.0f, 12.0f, -24.0f}};
    int scenario = 0;
    for (const int blockSize : blockSizes) {
        for (const float semitones : shifts) {
            m1::PitchShifter shifter;
            shifter.prepare(sr, blockSize);
            shifter.setSemitones(semitones);
            juce::AudioBuffer<float> block(2, blockSize);
            int sampleIndex = 0;
            bool finite = true;
            float peak = 0.0f;
            for (int pass = 0; pass < 24; ++pass) {
                for (int i = 0; i < blockSize; ++i, ++sampleIndex) {
                    const float sample = 0.25f * std::sin(
                        juce::MathConstants<float>::twoPi * 330.0f *
                        static_cast<float>(sampleIndex) / static_cast<float>(sr));
                    block.setSample(0, i, sample);
                    block.setSample(1, i, -sample);
                }
                if (pass == 5 && blockSize > 1)
                    block.setSample(0, blockSize / 2, std::numeric_limits<float>::quiet_NaN());
                if (pass == 11 && blockSize > 2)
                    block.setSample(1, blockSize / 3, std::numeric_limits<float>::infinity());
                shifter.process(block, blockSize);
                for (int i = 0; i < blockSize; ++i) {
                    const float left = block.getSample(0, i);
                    const float right = block.getSample(1, i);
                    finite = finite && std::isfinite(left) && std::isfinite(right);
                    if (std::isfinite(left)) peak = juce::jmax(peak, std::abs(left));
                    if (std::isfinite(right)) peak = juce::jmax(peak, std::abs(right));
                }
            }
            ++scenario;
            check(finite, "Pitch shifter finite output for block " + std::to_string(blockSize) +
                          " at " + std::to_string(static_cast<int>(semitones)) + " semitones");
            check(peak < 2.0f, "Pitch shifter bounded peak for block " +
                               std::to_string(blockSize) + " at " +
                               std::to_string(static_cast<int>(semitones)) + " semitones");
        }
    }
    check(scenario == 35, "All variable-block pitch stress scenarios executed");
}

int main() {
    testSharedDurationAlignment();
    testDurationAlignmentModes();
    testBpm();
    testBpmRejectsNonFiniteSamples();
    testMatchKey();
    testBpmBoundaries();
    testTransportTimestampSanitization();
    testTransportDiscontinuityDetection();
    testSeekOffsetReanchoring();
    testDeckTransitionFadeIn();
    testScratchInputSanitization();
    testScratchBoundaryPlayback();
    testScratchReversePlayback();
    testScratchCubicInterpolation();
    testPitchShifterRejectsNonFiniteControls();
    testPitchShifterScratchTransition();
    testPitchShifterFrequencyAccuracy();
    testMatchKeyPitchIsIndependentOfBpmSpeed();
    testSignalsmithQualityPitchEngine();
    testPitchShifterStereoImageCoherence();
    testPitchShifterTransitionClickSafety();
    testPitchShifterNonFiniteInputAndBlockStress();
    if (failures != 0) {
        std::cerr << failures << " DSP test(s) failed.\n";
        return 1;
    }
    std::cout << "All M-1 DSP analysis tests passed.\n";
    return 0;
}

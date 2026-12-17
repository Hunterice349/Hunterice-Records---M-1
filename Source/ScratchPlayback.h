#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <cmath>

namespace m1::scratch
{
// Host transport metadata is external input. Never allow NaN/Inf to enter
// the transport clock, seek offsets, or per-sample source positions.
inline double sanitizeTransportTime(double candidate, double fallback) noexcept
{
    if (std::isfinite(candidate))
        return candidate;
    return std::isfinite(fallback) ? fallback : 0.0;
}

// Keep a deck's source position stable when its playback ratio changes.
// A single transport-time snapshot must be used for both sides of the re-anchor.
inline double seekOffsetForPosition(double sourcePosition,
                                    double transportTime,
                                    double playbackRatio) noexcept
{
    if (!std::isfinite(sourcePosition) || !std::isfinite(transportTime) ||
        !std::isfinite(playbackRatio) || playbackRatio <= 0.0)
        return 0.0;
    const double offset = sourcePosition - transportTime * playbackRatio;
    return std::isfinite(offset) ? offset : 0.0;
}

// Sanitize mouse/automation input before it reaches scratch state.
inline double clampScratchPosition(double seconds, double duration, double sampleRate) noexcept
{
    if (!std::isfinite(seconds) || !std::isfinite(duration) ||
        !std::isfinite(sampleRate) || duration <= 0.0 || sampleRate <= 0.0)
        return 0.0;
    const double lastValid = std::max(0.0, duration - 1.0 / sampleRate);
    return juce::jlimit(0.0, lastValid, seconds);
}

inline double sanitizeScratchVelocity(double velocity, double sensitivity) noexcept
{
    if (!std::isfinite(velocity) || !std::isfinite(sensitivity))
        return 0.0;
    return juce::jlimit(-6.0, 6.0, velocity * sensitivity);
}

// Restart a short linear fade-in after a source-position discontinuity.
// The SmoothedValue must be configured with reset(sampleRate, fadeSeconds).
inline void beginFadeIn(juce::SmoothedValue<float>& fade) noexcept
{
    fade.setCurrentAndTargetValue(0.0f);
    fade.setTargetValue(1.0f);
}

// Detect host seeks, loop wraps and other transport jumps without
// treating normal block-to-block clock movement as a discontinuity.
inline bool isTransportDiscontinuity(double currentTime,
                                     double expectedTime,
                                     double tolerance) noexcept
{
    if (!std::isfinite(currentTime) || !std::isfinite(expectedTime) ||
        !std::isfinite(tolerance) || tolerance < 0.0)
        return true;
    return std::abs(currentTime - expectedTime) > tolerance;
}

inline double wrapSamplePosition(double position, int sampleCount) noexcept
{
    if (sampleCount <= 0 || !std::isfinite(position))
        return 0.0;

    const double length = static_cast<double>(sampleCount);
    double wrapped = std::fmod(position, length);
    if (wrapped < 0.0)
        wrapped += length;
    return wrapped;
}

inline float readWrappedSample(const juce::AudioBuffer<float>& audio,
                               int channel,
                               double position) noexcept
{
    const int sampleCount = audio.getNumSamples();
    const int channelCount = audio.getNumChannels();
    if (sampleCount <= 0 || channelCount <= 0 || !std::isfinite(position))
        return 0.0f;

    const double wrapped = wrapSamplePosition(position, sampleCount);
    const int first = static_cast<int>(wrapped);
    const int second = (first + 1) % sampleCount;
    const int safeChannel = juce::jlimit(0, channelCount - 1, channel);
    const float fraction = static_cast<float>(wrapped - first);
    const float* samples = audio.getReadPointer(safeChannel);
    const float value = samples[first] + (samples[second] - samples[first]) * fraction;
    return std::isfinite(value) ? value : 0.0f;
}
} // namespace m1::scratch

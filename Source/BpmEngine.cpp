#include "BpmEngine.h"
#include <algorithm>
#include <cmath>
#include <vector>
namespace m1 {
BpmResult detectBpm(const juce::AudioBuffer<float>& audio, double sampleRate) {
    BpmResult result;
    if (audio.getNumSamples() < 2 || audio.getNumChannels() < 1 ||
        !std::isfinite(sampleRate) || sampleRate < 8000.0) return result;
    constexpr int hop=512, window=1024;
    constexpr double minBpm=30.0, maxBpm=240.0;
    const int frames=audio.getNumSamples()/hop;
    if(frames<8) return result;
    std::vector<float> envelope(static_cast<size_t>(frames),0.0f);
    const int channels=std::min(2,audio.getNumChannels());
    double previousRms=0.0;
    for(int frame=0;frame<frames;++frame) {
        const int start=frame*hop, end=std::min(audio.getNumSamples(),start+window);
        double energy=0.0; int count=0;
        for(int c=0;c<channels;++c) {
            const auto* samples=audio.getReadPointer(c);
            for(int i=start;i<end;++i) {
                // Imported audio is external input. Ignore non-finite samples so
                // one damaged value cannot poison the entire RMS/onset envelope.
                const double v=std::isfinite(samples[i])?static_cast<double>(samples[i]):0.0;
                energy+=v*v; ++count;
            }
        }
        const double rms=count>0?std::sqrt(energy/count):0.0;
        envelope[static_cast<size_t>(frame)]=static_cast<float>(std::max(0.0,rms-previousRms));
        previousRms=rms;
    }
    double mean=0.0;
    for(float v:envelope) mean+=v;
    mean/=static_cast<double>(envelope.size());
    double variance=0.0;
    for(float& v:envelope) { v=static_cast<float>(v-mean); variance+=static_cast<double>(v)*v; }
    if(variance<1.0e-10) return result;
    const double fps=sampleRate/hop;
    const int minLag=std::max(1,static_cast<int>(std::floor(fps*60.0/maxBpm)));
    const int maxLag=std::min(frames-2,static_cast<int>(std::ceil(fps*60.0/minBpm)));
    if(maxLag<=minLag) return result;
    std::vector<double> scores(static_cast<size_t>(maxLag+1),0.0);
    for(int lag=minLag;lag<=maxLag;++lag) {
        double sum=0.0,normA=0.0,normB=0.0;
        for(int i=lag;i<frames;++i) {
            const double a=envelope[static_cast<size_t>(i)], b=envelope[static_cast<size_t>(i-lag)];
            sum+=a*b; normA+=a*a; normB+=b*b;
        }
        scores[static_cast<size_t>(lag)]=sum/std::sqrt(std::max(1.0e-18,normA*normB));
    }
    // Autocorrelation can have a stronger peak at a bar/subharmonic period
    // than at the actual beat (for example, 90 BPM reported as 45 BPM).
    // Find the strongest local peak, then select the fastest credible local
    // peak within 70% of it. This avoids blindly doubling slow estimates and
    // rejects weak subdivisions that are not supported by the onset pattern.
    double strongestPeak = 0.0;
    for (int lag=minLag; lag<=maxLag; ++lag) {
        const double left = lag > minLag ? scores[static_cast<size_t>(lag-1)] : -1.0;
        const double right = lag < maxLag ? scores[static_cast<size_t>(lag+1)] : -1.0;
        if (scores[static_cast<size_t>(lag)] >= left &&
            scores[static_cast<size_t>(lag)] >= right)
            strongestPeak = std::max(strongestPeak, scores[static_cast<size_t>(lag)]);
    }
    const double crediblePeak = std::max(0.015, strongestPeak * 0.70);
    int bestLag=0;
    double bestScore=-1.0;
    // Smaller lag means a faster tempo. The first credible peak favors the
    // beat pulse over a stronger every-other-beat accent.
    for (int lag=minLag; lag<=maxLag; ++lag) {
        const double score = scores[static_cast<size_t>(lag)];
        const double left = lag > minLag ? scores[static_cast<size_t>(lag-1)] : -1.0;
        const double right = lag < maxLag ? scores[static_cast<size_t>(lag+1)] : -1.0;
        if (score >= left && score >= right && score >= crediblePeak) {
            bestLag=lag;
            bestScore=score;
            break;
        }
    }
    if(bestLag==0 || bestScore<0.015) return result;
    double refinedLag=static_cast<double>(bestLag);
    if(bestLag>minLag && bestLag<maxLag) {
        const double l=scores[static_cast<size_t>(bestLag-1)];
        const double c=scores[static_cast<size_t>(bestLag)];
        const double r=scores[static_cast<size_t>(bestLag+1)];
        const double denom=l-2.0*c+r;
        if(std::abs(denom)>1.0e-12)
            refinedLag+=juce::jlimit(-0.5,0.5,0.5*(l-r)/denom);
    }
    double bpm=60.0*fps/refinedLag;
    constexpr double boundaryTolerance=0.02;

    // Keep estimates just outside the supported range at the nearest boundary.
    // Only perform octave folding when the estimate is clearly outside tolerance.
    if(bpm<minBpm) {
        if(bpm>=minBpm*(1.0-boundaryTolerance)) {
            bpm=minBpm;
        } else {
            while(bpm<minBpm) bpm*=2.0;
        }
    }
    if(bpm>maxBpm) {
        if(bpm<=maxBpm*(1.0+boundaryTolerance)) {
            bpm=maxBpm;
        } else {
            while(bpm>maxBpm) bpm*=0.5;
        }
    }
    if(!std::isfinite(bpm) || bpm<minBpm || bpm>maxBpm) return result;
    double meanScore=0.0;
    for(int lag=minLag;lag<=maxLag;++lag) meanScore+=scores[static_cast<size_t>(lag)];
    meanScore/=static_cast<double>(maxLag-minLag+1);
    result.bpm=bpm;
    result.confidence=static_cast<float>(juce::jlimit(0.0,1.0,(bestScore-meanScore)*2.0));
    if(result.confidence<0.02f) result={};
    return result;
}
}

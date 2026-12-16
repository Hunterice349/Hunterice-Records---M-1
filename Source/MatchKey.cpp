#include "MatchKey.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace m1 {
namespace {
constexpr std::array<const char*, 12> noteNames{
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
constexpr std::array<float, 12> majorProfile{
    6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f,
    2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f
};
constexpr std::array<float, 12> minorProfile{
    6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f,
    2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f
};
float correlation(const std::array<double,12>& chroma,
                  const std::array<float,12>& profile, int tonic) {
    double a=0.0,b=0.0,aa=0.0,bb=0.0;
    for(int i=0;i<12;++i) {
        const double x=chroma[static_cast<size_t>((i+tonic)%12)];
        const double y=profile[static_cast<size_t>(i)];
        a+=x; b+=y; aa+=x*x; bb+=y*y;
    }
    const double covariance=[&]{
        double v=0.0;
        for(int i=0;i<12;++i)
            v+=(chroma[static_cast<size_t>((i+tonic)%12)]-a/12.0)*
               (profile[static_cast<size_t>(i)]-b/12.0);
        return v;
    }();
    const double denom=std::sqrt(std::max(1.0e-18,(aa-a*a/12.0)*(bb-b*b/12.0)));
    return static_cast<float>(covariance/denom);
}
}

juce::String KeyResult::name() const {
    if(tonic<0 || tonic>11) return "Unknown";
    return juce::String(noteNames[static_cast<size_t>(tonic)]) + (minor ? " minor" : " major");
}

KeyResult detectKey(const juce::AudioBuffer<float>& audio, double sampleRate) {
    KeyResult result;
    constexpr int order=12, fftSize=1<<order, hop=2048;
    if(audio.getNumSamples()<fftSize || audio.getNumChannels()<1 ||
       !std::isfinite(sampleRate) || sampleRate<8000.0) return result;

    juce::dsp::FFT fft(order);
    juce::dsp::WindowingFunction<float> window(
        fftSize, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<float> frame(static_cast<size_t>(fftSize*2),0.0f);
    std::array<double,12> chroma{};
    const int channelCount=std::min(2,audio.getNumChannels());
    const int availableFrames=1+(audio.getNumSamples()-fftSize)/hop;
    const int frameCount=std::min(180,availableFrames);
    // Analyse the whole track, not only its opening seconds. When the input is
    // longer than the frame budget, distribute FFT windows evenly over time.
    // This avoids missing the key when an intro is silent, percussive, or atonal.
    const int lastOffset=audio.getNumSamples()-fftSize;
    const double frameStride=frameCount>1
        ? static_cast<double>(lastOffset)/static_cast<double>(frameCount-1)
        : 0.0;
    int usefulFrames=0;

    for(int f=0;f<frameCount;++f) {
        std::fill(frame.begin(),frame.end(),0.0f);
        const int offset=juce::jlimit(0,lastOffset,static_cast<int>(std::lround(frameStride*f)));
        // Analyse channels independently before combining chroma. Averaging
        // stereo waveforms first can cancel valid musical content when the
        // channels have opposite polarity or a strong phase offset.
        double frameEnergy=0.0;
        for(int c=0;c<channelCount;++c) {
            std::fill(frame.begin(),frame.end(),0.0f);
            for(int i=0;i<fftSize;++i)
                frame[static_cast<size_t>(i)]=audio.getSample(c,offset+i);
            window.multiplyWithWindowingTable(frame.data(),fftSize);
            fft.performFrequencyOnlyForwardTransform(frame.data());
            for(int bin=2;bin<fftSize/2;++bin) {
                const double frequency=static_cast<double>(bin)*sampleRate/fftSize;
                if(frequency<55.0 || frequency>2100.0) continue;
                const double magnitude=frame[static_cast<size_t>(bin)];
                if(!std::isfinite(magnitude) || magnitude<=1.0e-8) continue;
                const double midi=69.0+12.0*std::log2(frequency/440.0);
                const int nearest=static_cast<int>(std::lround(midi));
                const double cents=std::abs(midi-nearest);
                if(cents>0.48) continue;
                const int pitchClass=(nearest%12+12)%12;
                const double weight=std::sqrt(magnitude);
                chroma[static_cast<size_t>(pitchClass)]+=weight;
                frameEnergy+=weight;
            }
        }
        if(frameEnergy>1.0e-6) ++usefulFrames;
    }

    const double total=std::accumulate(chroma.begin(),chroma.end(),0.0);
    if(usefulFrames<3 || total<1.0e-5) return result;
    for(auto& value:chroma) value/=total;
    for(size_t i=0;i<chroma.size();++i) result.chroma[i]=static_cast<float>(chroma[i]);

    float best=-2.0f, second=-2.0f;
    int bestTonic=-1; bool bestMinor=false;
    for(int tonic=0;tonic<12;++tonic) {
        const float major=correlation(chroma,majorProfile,tonic);
        const float minor=correlation(chroma,minorProfile,tonic);
        for(const auto& candidate : {std::pair<float,bool>{major,false},
                                    std::pair<float,bool>{minor,true}}) {
            if(candidate.first>best) {
                second=best; best=candidate.first;
                bestTonic=tonic; bestMinor=candidate.second;
            } else if(candidate.first>second) second=candidate.first;
        }
    }
    result.tonic=bestTonic;
    result.minor=bestMinor;
    result.confidence=juce::jlimit(0.0f,1.0f,(best-second)*2.5f);
    if(best<0.05f || result.confidence<0.015f) result.tonic=-1;
    return result;
}

int findBestMatchShift(const KeyResult& source,const KeyResult& target) noexcept {
    if(source.tonic<0 || target.tonic<0) return 0;
    double sourceEnergy=0.0,targetEnergy=0.0;
    for(int i=0;i<12;++i) {
        sourceEnergy+=static_cast<double>(source.chroma[static_cast<size_t>(i)])*source.chroma[static_cast<size_t>(i)];
        targetEnergy+=static_cast<double>(target.chroma[static_cast<size_t>(i)])*target.chroma[static_cast<size_t>(i)];
    }
    if(sourceEnergy<1.0e-12 || targetEnergy<1.0e-12) {
        int fallback=(target.tonic-source.tonic+12)%12;
        if(fallback>6) fallback-=12;
        return fallback;
    }
    const double norm=std::sqrt(sourceEnergy*targetEnergy);
    int bestShift=0;
    double bestScore=-1.0e9;
    for(int shift=-6;shift<=6;++shift) {
        double score=0.0;
        for(int note=0;note<12;++note) {
            const int shifted=(note+shift+12)%12;
            score+=static_cast<double>(source.chroma[static_cast<size_t>(note)])*
                   target.chroma[static_cast<size_t>(shifted)];
        }
        score/=norm;
        const int shiftedTonic=(source.tonic+shift+12)%12;
        if(shiftedTonic==target.tonic) score+=0.12;
        // Prefer a small move only when the tonal-fit scores are effectively tied.
        score-=0.0015*std::abs(shift);
        if(score>bestScore) { bestScore=score; bestShift=shift; }
    }
    return bestShift;
}

void PitchShifter::prepare(double sr, int) {
    sampleRate=juce::jlimit(8000.0,192000.0,sr);
    smoothingCoefficient=std::exp(-1.0f/static_cast<float>(0.020*sampleRate));
    reset();
}

void PitchShifter::reset() noexcept {
    for(auto& channel:delay) channel.fill(0.0f);
    writePosition={{0,0}};
    phase={{0.0f,0.5f}};
    ratio=1.0f;
    targetRatio=1.0f;
}

void PitchShifter::setSemitones(float semitones) noexcept {
    const float safe=juce::jlimit(-24.0f,24.0f,semitones);
    targetRatio=std::pow(2.0f,safe/12.0f);
}

void PitchShifter::process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept {
    const int channels=std::min(2,buffer.getNumChannels());
    const int samplesToProcess=numSamples<0?buffer.getNumSamples():juce::jlimit(0,buffer.getNumSamples(),numSamples);
    if(channels<1 || samplesToProcess<1) return;

    const float delayLength=static_cast<float>(sampleRate*0.075);
    const float safeDelay=juce::jmin(delayLength,static_cast<float>(ringSize-4));
    const float smoothing=1.0f-smoothingCoefficient;

    // Smooth the pitch ratio per sample. This keeps automation and Match Key
    // updates from abruptly reversing the delay-head motion at block edges.
    for(int i=0;i<samplesToProcess;++i) {
        ratio+=(targetRatio-ratio)*smoothing;
        const float phaseStep=juce::jlimit(
            0.0f,0.02f,std::abs(1.0f-ratio)/juce::jmax(2.0f,safeDelay));

        if(std::abs(ratio-1.0f)<1.0e-5f) {
            for(int channel=0;channel<channels;++channel) {
                const float input=buffer.getSample(channel,i);
                auto& ring=delay[static_cast<size_t>(channel)];
                int& write=writePosition[static_cast<size_t>(channel)];
                ring[static_cast<size_t>(write)]=std::isfinite(input)?input:0.0f;
                write=(write+1)&(ringSize-1);
            }
            continue;
        }

        const float direction=ratio>1.0f?-1.0f:1.0f;
        for(int channel=0;channel<channels;++channel) {
            auto* samples=buffer.getWritePointer(channel);
            auto& ring=delay[static_cast<size_t>(channel)];
            int& write=writePosition[static_cast<size_t>(channel)];
            float& p=phase[static_cast<size_t>(channel)];
            const float input=samples[i];
            ring[static_cast<size_t>(write)]=std::isfinite(input)?input:0.0f;

            const float p1=p;
            float p2=p+0.5f;
            if(p2>=1.0f) p2-=1.0f;
            const float d1=juce::jlimit(2.0f,safeDelay,
                direction<0.0f?(1.0f-p1)*safeDelay:p1*safeDelay);
            const float d2=juce::jlimit(2.0f,safeDelay,
                direction<0.0f?(1.0f-p2)*safeDelay:p2*safeDelay);
            auto read=[&](float d) noexcept {
                float pos=static_cast<float>(write)-d;
                while(pos<0.0f) pos+=static_cast<float>(ringSize);
                const int index=static_cast<int>(pos);
                const int next=(index+1)&(ringSize-1);
                const float fraction=pos-static_cast<float>(index);
                return ring[static_cast<size_t>(index)]*(1.0f-fraction)+
                       ring[static_cast<size_t>(next)]*fraction;
            };
            const float w1=0.5f-0.5f*std::cos(juce::MathConstants<float>::twoPi*p1);
            const float w2=0.5f-0.5f*std::cos(juce::MathConstants<float>::twoPi*p2);
            const float weightSum=juce::jmax(1.0e-5f,w1+w2);
            samples[i]=(read(d1)*w1+read(d2)*w2)/weightSum;

            p+=phaseStep;
            if(p>=1.0f) p-=1.0f;
            write=(write+1)&(ringSize-1);
        }
    }
}

void PitchShifter::setSemitones(float semitones) noexcept {
    const float safe=juce::jlimit(-24.0f,24.0f,semitones);
    ratio=std::pow(2.0f,safe/12.0f);
    const float safeDelay=juce::jmin(static_cast<float>(sampleRate*0.075),static_cast<float>(ringSize-4));
    phaseStep=juce::jlimit(0.0f,0.02f,std::abs(1.0f-ratio)/juce::jmax(2.0f,safeDelay));
}

void PitchShifter::process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept {
    const int channels=std::min(2,buffer.getNumChannels());
    const int samplesToProcess=numSamples<0?buffer.getNumSamples():juce::jlimit(0,buffer.getNumSamples(),numSamples);
    if(channels<1 || samplesToProcess<1) return;

    // Keep the delay history warm while running at unity ratio. Scratch
    // temporarily bypasses pitch correction; without this history update,
    // re-enabling key/BPM compensation would replay stale pre-scratch audio.
    if(std::abs(ratio-1.0f)<1.0e-5f) {
        for(int c=0;c<channels;++c) {
            const auto* samples=buffer.getReadPointer(c);
            auto& ring=delay[static_cast<size_t>(c)];
            int& write=writePosition[static_cast<size_t>(c)];
            for(int i=0;i<samplesToProcess;++i) {
                ring[static_cast<size_t>(write)]=std::isfinite(samples[i])?samples[i]:0.0f;
                write=(write+1)&(ringSize-1);
            }
        }
        return;
    }

    const float delayLength=static_cast<float>(sampleRate*0.075);
    const float maxReadable=static_cast<float>(ringSize-4);
    const float safeDelay=juce::jmin(delayLength,maxReadable);
    const float direction=ratio>1.0f ? -1.0f : 1.0f;

    for(int c=0;c<channels;++c) {
        auto* samples=buffer.getWritePointer(c);
        auto& ring=delay[static_cast<size_t>(c)];
        int& write=writePosition[static_cast<size_t>(c)];
        float& p=phase[static_cast<size_t>(c)];
        for(int i=0;i<samplesToProcess;++i) {
            const float input=samples[i];
            ring[static_cast<size_t>(write)]=std::isfinite(input)?input:0.0f;
            const float p1=p;
            float p2=p+0.5f; if(p2>=1.0f)p2-=1.0f;
            const float d1=juce::jlimit(2.0f,safeDelay, direction<0.0f ? (1.0f-p1)*safeDelay : p1*safeDelay);
            const float d2=juce::jlimit(2.0f,safeDelay, direction<0.0f ? (1.0f-p2)*safeDelay : p2*safeDelay);
            auto read=[&](float d) noexcept {
                float pos=static_cast<float>(write)-d;
                while(pos<0.0f)pos+=static_cast<float>(ringSize);
                const int index=static_cast<int>(pos);
                const int next=(index+1)&(ringSize-1);
                const float frac=pos-static_cast<float>(index);
                return ring[static_cast<size_t>(index)]*(1.0f-frac)+ring[static_cast<size_t>(next)]*frac;
            };
            const float w1=0.5f-0.5f*std::cos(juce::MathConstants<float>::twoPi*p1);
            const float w2=0.5f-0.5f*std::cos(juce::MathConstants<float>::twoPi*p2);
            const float sum=juce::jmax(1.0e-5f,w1+w2);
            samples[i]=(read(d1)*w1+read(d2)*w2)/sum;
            p+=phaseStep;
            if(p>=1.0f)p-=1.0f;
            write=(write+1)&(ringSize-1);
        }
    }
}
}

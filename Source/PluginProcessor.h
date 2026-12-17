#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>
#include "MatchKey.h"
#include "BpmEngine.h"
#include "DurationAlignment.h"

class HuntericeRecordsM1AudioProcessor final : public juce::AudioProcessor {
public:
 using juce::AudioProcessor::processBlock;
 struct Track { juce::AudioBuffer<float> audio; double rate=48000.0; juce::String path; std::vector<float> peaks; };
 struct StemSet { std::array<juce::AudioBuffer<float>,4> audio; double rate=48000.0; int samples=0; juce::String directory; };
 HuntericeRecordsM1AudioProcessor(); ~HuntericeRecordsM1AudioProcessor() override;
 void prepareToPlay(double,int) override; void releaseResources() override {}
 bool isBusesLayoutSupported(const BusesLayout&) const override;
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
 juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override{return true;}
 const juce::String getName() const override{return JucePlugin_Name;}
 bool acceptsMidi() const override{return false;} bool producesMidi() const override{return false;} bool isMidiEffect() const override{return false;}
 double getTailLengthSeconds() const override{return 0.0;}
 int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{}
 const juce::String getProgramName(int) override{return {};} void changeProgramName(int,const juce::String&) override{}
 void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*,int) override;
 juce::AudioProcessorValueTreeState parameters;
 void loadTrackAsync(int,const juce::File&,std::function<void(bool,juce::String)> = {});
 void clearTrack(int);
 std::uint64_t getTrackRevision(int) const noexcept;
 bool loadTrack(int,const juce::File&,juce::String&,const std::function<bool()>& shouldCancel = {});
 std::shared_ptr<const Track> getTrack(int) const;
 std::shared_ptr<const StemSet> getStemSet(int) const;
 void loadStemSetAsync(int,const juce::File&,std::function<void(bool,juce::String)> = {});
 void installStemSet(int,std::shared_ptr<const StemSet>);
 void adjustBpm(int,double); void setBpm(int,double); double getBpm(int) const;
 void setDurationAlignmentMode(m1::DurationAlignmentMode mode) noexcept { durationAlignmentMode.store(static_cast<int>(mode),std::memory_order_release); }
 m1::DurationAlignmentMode getDurationAlignmentMode() const noexcept { return static_cast<m1::DurationAlignmentMode>(durationAlignmentMode.load(std::memory_order_acquire)); } double getDetectedBpm(int) const; bool isHostBpmAvailable() const noexcept; double getPlaybackRatio(int) const noexcept; void setLoopEnabled(int,bool) noexcept; bool isLoopEnabled(int) const noexcept; void seek(int,double); double position(int) const; void beginScratch(int,double); void updateScratch(int,double,double); void endScratch(int); void collectRetired();
 void setEditorSize(int width,int height) noexcept; juce::Point<int> getEditorSize() const noexcept;
 void matchKeyAsync(int,std::function<void(bool,juce::String)> = {});
 void separateTrackAsync(int,const juce::File&,const juce::File&,std::function<void(bool,juce::String)> = {});
 void cancelSeparation() noexcept;
 void exportProcessedStemsAsync(int,const juce::File&,std::function<void(bool,juce::String)> = {});
 juce::String getDetectedKey(int) const;
 float getPitchShift(int) const;
 static juce::AudioProcessorValueTreeState::ParameterLayout makeParameters();
private:
 struct CallbackGate { std::mutex mutex; HuntericeRecordsM1AudioProcessor* owner=nullptr; };
 std::shared_ptr<CallbackGate> callbackGate;
 friend class M1KeyMatch;
 friend class M1StemExportJob;
 struct DState {
  float low180[2]{}, low4k[2]{}, compEnvelope[2]{}, limiterEnvelope[2]{}, transientEnvelope[2]{};
  float thresholdDb=-18.0f, ratio=2.2f, lowDb=0.0f, midDb=0.0f, highDb=0.0f, ceilingDb=-1.0f, transient=0.0f, autoEnvelope=0.0f;
 };
 static void processD(DState&,float&,float&,double,float,float,float,float,float,float,float,bool) noexcept;
 void restorePath(int,juce::String,double targetBpm=0.0,juce::String stemPath={});
 void applyMatchKey(int,const m1::KeyResult&,const m1::KeyResult&);
 std::shared_ptr<Track> a,b;
 std::array<std::atomic<std::uint64_t>,2> trackRevision{};
 std::shared_ptr<const StemSet> stemsA,stemsB;
 std::vector<std::shared_ptr<Track>> retired;
 std::vector<std::shared_ptr<const StemSet>> retiredStemSets;
 std::mutex retiredMutex;
 std::array<juce::SmoothedValue<float>,4> stemLevelA,stemLevelB;
 using RawParameter = std::atomic<float>;
 std::array<std::array<RawParameter*,4>,2> stemGainParams{},stemMuteParams{},stemSoloParams{};
 std::array<std::array<RawParameter*,9>,2> deckDParams{};
 std::array<RawParameter*,2> mixParams{},panParams{};
 RawParameter* colorParam=nullptr;
 juce::ThreadPool imports{1};
 juce::ThreadPool duJobs{1};
 std::atomic<double> bpmA{120.0},bpmB{120.0},bpmOffsetA{0.0},bpmOffsetB{0.0},detectedBpmA{120.0},detectedBpmB{120.0},seekA{0.0},seekB{0.0},hostTime{0.0},hostBpm{120.0};
 std::atomic<bool> hostBpmAvailable{false};
 std::atomic<bool> loopA{false},loopB{false};
 std::atomic<int> durationAlignmentMode{0};
 std::atomic<double> scratchPositionA{0.0},scratchPositionB{0.0},scratchVelocityA{0.0},scratchVelocityB{0.0};
 std::atomic<bool> scratchActiveA{false},scratchActiveB{false};
 // UI-side source jumps are versioned so the audio thread can reset only the affected deck.
 std::atomic<std::uint64_t> deckRevisionA{0},deckRevisionB{0};
 std::uint64_t audioRevisionA=0,audioRevisionB=0;
 std::atomic<int> editorWidth{1032},editorHeight{576};
 std::atomic<int> keyA{-1},keyB{-1};
 std::atomic<bool> minorA{false},minorB{false};
 std::atomic<float> pitchShiftA{0.0f},pitchShiftB{0.0f};
 m1::PitchShifter shifterA,shifterB;
 juce::AudioBuffer<float> deckBufferA,deckBufferB;
 double rate=48000.0, fallbackTime=0.0;
 // Audio-thread-only transport continuity tracking for safe seek/loop handling.
 double expectedNextTransportTime=0.0;
 bool wasPlaying=false, hasPreviousTransport=false;
 juce::SmoothedValue<float> gainA,gainB,panA,panB,colorA,colorB;
 juce::SmoothedValue<float> transitionFadeA,transitionFadeB;
 DState dStateA,dStateB;
 float masterLimiterEnvelope=0.0f;
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HuntericeRecordsM1AudioProcessor)
};

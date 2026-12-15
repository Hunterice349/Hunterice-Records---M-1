#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>
#include <numeric>

namespace {
float readSample(const juce::AudioBuffer<float>& b,int c,double p) noexcept {
 const int n=b.getNumSamples(); if(n<1)return 0.0f;
 p=std::fmod(std::max(0.0,p),double(n));
 const int x=int(p),y=(x+1)%n,cx=juce::jlimit(0,b.getNumChannels()-1,c);
 const float f=float(p-x); const auto*d=b.getReadPointer(cx);
 const float v=d[x]+(d[y]-d[x])*f;
 return std::isfinite(v)?v:0.0f;
}
class M1Import final:public juce::ThreadPoolJob{
public:
 M1Import(HuntericeRecordsM1AudioProcessor&p,int i,juce::File f,std::function<void(bool,juce::String)> cb)
  :ThreadPoolJob("M-1 import"),owner(p),index(i),file(std::move(f)),done(std::move(cb)){}
 JobStatus runJob() override {
  juce::String e;const bool ok=owner.loadTrack(index,file,e);
  if(done){auto cb=done;juce::MessageManager::callAsync([cb,ok,e]{cb(ok,e);});}
  return jobHasFinished;
 }
private:
 HuntericeRecordsM1AudioProcessor&owner;int index;juce::File file;std::function<void(bool,juce::String)>done;
};
}

class M1KeyMatch final : public juce::ThreadPoolJob {
public:
 M1KeyMatch(HuntericeRecordsM1AudioProcessor& p,int deck,std::function<void(bool,juce::String)> cb) : ThreadPoolJob("M-1 Match Key"),owner(p),sourceDeck(deck),done(std::move(cb)) {}
 JobStatus runJob() override {
  auto a=owner.getTrack(0), b=owner.getTrack(1);
  if(!a||!b){finish(false,"Load both decks before using Match Key.");return jobHasFinished;}
  auto ka=m1::detectKey(a->audio,a->rate); auto kb=m1::detectKey(b->audio,b->rate);
  if(ka.tonic<0||kb.tonic<0){finish(false,"Could not detect a stable musical key. Try a longer tonal section.");return jobHasFinished;}
  const auto& from=sourceDeck==0?ka:kb; const auto& to=sourceDeck==0?kb:ka;
  int shift=(to.tonic-from.tonic+12)%12; if(shift>6)shift-=12;
  owner.applyMatchKey(sourceDeck,ka,kb);
  finish(true,juce::String(sourceDeck==0?"Deck A: ":"Deck B: ")+from.name()+" -> "+to.name()+" ("+(shift>=0?"+":"")+juce::String(shift)+" semitones)");
  return jobHasFinished;
 }
private:
 void finish(bool ok,juce::String message){if(done){auto cb=done;juce::MessageManager::callAsync([cb,ok,message]{cb(ok,message);});}}
 HuntericeRecordsM1AudioProcessor& owner; int sourceDeck; std::function<void(bool,juce::String)> done;
};
HuntericeRecordsM1AudioProcessor::HuntericeRecordsM1AudioProcessor()
 :AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
  parameters(*this,nullptr,"M1_STATE",makeParameters()){}
HuntericeRecordsM1AudioProcessor::~HuntericeRecordsM1AudioProcessor(){imports.removeAllJobs(true,-1);}

juce::AudioProcessorValueTreeState::ParameterLayout HuntericeRecordsM1AudioProcessor::makeParameters(){
 using P=juce::AudioParameterFloat;
 juce::AudioProcessorValueTreeState::ParameterLayout p;
 p.add(std::make_unique<P>("mixA","Track A Mix",0.0f,1.0f,0.85f));
 p.add(std::make_unique<P>("panA","Track A Pan",-1.0f,1.0f,0.0f));
 p.add(std::make_unique<P>("mixB","Track B Mix",0.0f,1.0f,0.85f));
 p.add(std::make_unique<P>("panB","Track B Pan",-1.0f,1.0f,0.0f));
 p.add(std::make_unique<P>("color","Display Color",0.0f,1.0f,0.58f));
 p.add(std::make_unique<P>("scratch","Scratch",0.0f,1.0f,0.0f));
 for(const auto& deck : {juce::String("A"),juce::String("B")}){
  p.add(std::make_unique<juce::AudioParameterBool>("dEnable"+deck,"D Rack "+deck,false));
  p.add(std::make_unique<juce::AudioParameterBool>("dAuto"+deck,"D Auto "+deck,true));
  p.add(std::make_unique<P>("dThreshold"+deck,"D Compressor Threshold "+deck,-36.0f,0.0f,-18.0f));
  p.add(std::make_unique<P>("dRatio"+deck,"D Compressor Ratio "+deck,1.0f,10.0f,2.2f));
  p.add(std::make_unique<P>("dLow"+deck,"D EQ Low "+deck,-12.0f,12.0f,0.0f));
  p.add(std::make_unique<P>("dMid"+deck,"D EQ Mid "+deck,-12.0f,12.0f,0.0f));
  p.add(std::make_unique<P>("dHigh"+deck,"D EQ High "+deck,-12.0f,12.0f,0.0f));
  p.add(std::make_unique<P>("dLimit"+deck,"D Limiter Ceiling "+deck,-6.0f,-0.1f,-1.0f));
  p.add(std::make_unique<P>("dTransient"+deck,"D Transient "+deck,0.0f,1.0f,0.0f));
 }
 return p;
}

void HuntericeRecordsM1AudioProcessor::prepareToPlay(double sr,int maximumBlockSize){
 rate=juce::jmax(8000.0,sr);fallbackTime=0;
 const int safeBlock=juce::jmax(1,maximumBlockSize);
 deckBufferA.setSize(2,safeBlock); deckBufferB.setSize(2,safeBlock);
 shifterA.prepare(rate,safeBlock); shifterB.prepare(rate,safeBlock);
 for(auto*s:{&gainA,&gainB,&panA,&panB})s->reset(rate,0.025);
 gainA.setCurrentAndTargetValue(.5f);gainB.setCurrentAndTargetValue(.5f);
 panA.setCurrentAndTargetValue(0);panB.setCurrentAndTargetValue(0);
 dStateA=DState{};dStateB=DState{};masterLimiterEnvelope=0.0f;
}

bool HuntericeRecordsM1AudioProcessor::isBusesLayoutSupported(const BusesLayout&l)const{
 auto o=l.getMainOutputChannelSet();
 return o==juce::AudioChannelSet::mono()||o==juce::AudioChannelSet::stereo();
}

void HuntericeRecordsM1AudioProcessor::processD(DState& state,float& left,float& right,double sr,
 float threshold,float ratio,float lowDb,float midDb,float highDb,float ceilingDb,float transient,bool autoThreshold) noexcept {
 const float controlSmooth=float(1.0-std::exp(-1.0/(sr*0.025)));
 if(autoThreshold){
  const float detector=juce::jmax(std::abs(left),std::abs(right));
  const float detectorCoeff=float(std::exp(-1.0/(sr*(detector>state.autoEnvelope?0.035:0.280))));
  state.autoEnvelope=detectorCoeff*state.autoEnvelope+(1.0f-detectorCoeff)*detector;
  const float levelDb=juce::Decibels::gainToDecibels(juce::jmax(state.autoEnvelope,1.0e-5f));
  threshold=juce::jlimit(-36.0f,-6.0f,levelDb-6.0f);
 }
 state.thresholdDb+=(threshold-state.thresholdDb)*controlSmooth;
 state.ratio+=(ratio-state.ratio)*controlSmooth;
 state.lowDb+=(lowDb-state.lowDb)*controlSmooth;
 state.midDb+=(midDb-state.midDb)*controlSmooth;
 state.highDb+=(highDb-state.highDb)*controlSmooth;
 state.ceilingDb+=(ceilingDb-state.ceilingDb)*controlSmooth;
 state.transient+=(transient-state.transient)*controlSmooth;
 const float lowAlpha=float(1.0-std::exp(-2.0*juce::MathConstants<double>::pi*180.0/sr));
 const float highAlpha=float(1.0-std::exp(-2.0*juce::MathConstants<double>::pi*4200.0/sr));
 const float attackComp=float(std::exp(-1.0/(sr*0.012)));
 const float releaseComp=float(std::exp(-1.0/(sr*0.110)));
 const float attackLimit=float(std::exp(-1.0/(sr*0.0015)));
 const float releaseLimit=float(std::exp(-1.0/(sr*0.075)));
 const float lowGain=juce::Decibels::decibelsToGain(state.lowDb);
 const float midGain=juce::Decibels::decibelsToGain(state.midDb);
 const float highGain=juce::Decibels::decibelsToGain(state.highDb);
 const float thresholdGain=juce::Decibels::decibelsToGain(state.thresholdDb);
 const float ceilingGain=juce::Decibels::decibelsToGain(state.ceilingDb);
 const float safeRatio=juce::jmax(1.0f,state.ratio);
 auto run=[&](float input,int ch) noexcept {
  state.low180[ch]+=lowAlpha*(input-state.low180[ch]);
  state.low4k[ch]+=highAlpha*(input-state.low4k[ch]);
  const float low=state.low180[ch];
  const float high=input-state.low4k[ch];
  const float mid=input-low-high;
  float v=low*lowGain+mid*midGain+high*highGain;
  const float transientAlpha=float(1.0-std::exp(-1.0/(sr*0.018)));
  state.transientEnvelope[ch]+=transientAlpha*(v-state.transientEnvelope[ch]);
  v+=(v-state.transientEnvelope[ch])*state.transient;
  const float level=std::abs(v);
  const float compCoeff=level>state.compEnvelope[ch]?attackComp:releaseComp;
  state.compEnvelope[ch]=compCoeff*state.compEnvelope[ch]+(1.0f-compCoeff)*level;
  float compGain=1.0f;
  if(state.compEnvelope[ch]>thresholdGain && state.compEnvelope[ch]>1.0e-8f){
   const float compressed=thresholdGain*std::pow(state.compEnvelope[ch]/thresholdGain,1.0f/safeRatio);
   compGain=compressed/state.compEnvelope[ch];
  }
  v*=compGain;
  const float post=std::abs(v);
  const float limitCoeff=post>state.limiterEnvelope[ch]?attackLimit:releaseLimit;
  state.limiterEnvelope[ch]=limitCoeff*state.limiterEnvelope[ch]+(1.0f-limitCoeff)*post;
  if(state.limiterEnvelope[ch]>ceilingGain && state.limiterEnvelope[ch]>1.0e-8f)
   v*=ceilingGain/state.limiterEnvelope[ch];
  return std::isfinite(v)?v:0.0f;
 };
 left=run(left,0);right=run(right,1);
}

void HuntericeRecordsM1AudioProcessor::processBlock(juce::AudioBuffer<float>&out,juce::MidiBuffer&){
 juce::ScopedNoDenormals nd;out.clear();auto*ph=getPlayHead();if(!ph)return;
 auto pos=ph->getPosition();if(!pos||!pos->getIsPlaying()){fallbackTime=0;hostTime.store(0);return;}
 const auto timeInSeconds=pos->getTimeInSeconds();
 const double t=timeInSeconds.orFallback(fallbackTime);fallbackTime=t+out.getNumSamples()/rate;hostTime.store(t);
 auto ta=std::atomic_load(&a),tb=std::atomic_load(&b);if(!ta&&!tb)return;
 shifterA.setSemitones(pitchShiftA.load()); shifterB.setSemitones(pitchShiftB.load());
 const int block=juce::jmin(out.getNumSamples(),deckBufferA.getNumSamples());
 deckBufferA.clear(0,block);deckBufferA.clear(1,block);deckBufferB.clear(0,block);deckBufferB.clear(1,block);
 gainA.setTargetValue(std::pow(parameters.getRawParameterValue("mixA")->load(),2.0f)*.5f);
 gainB.setTargetValue(std::pow(parameters.getRawParameterValue("mixB")->load(),2.0f)*.5f);
 panA.setTargetValue(parameters.getRawParameterValue("panA")->load());
 panB.setTargetValue(parameters.getRawParameterValue("panB")->load());
 const bool dEnableA=parameters.getRawParameterValue("dEnableA")->load()>.5f;
 const bool dEnableB=parameters.getRawParameterValue("dEnableB")->load()>.5f;
 const bool dAutoA=parameters.getRawParameterValue("dAutoA")->load()>.5f;
 const bool dAutoB=parameters.getRawParameterValue("dAutoB")->load()>.5f;
 const auto get=[this](const juce::String&id,float fallback){auto*v=parameters.getRawParameterValue(id);return v?v->load():fallback;};
 const float thA=get("dThresholdA",-18),raA=get("dRatioA",2.2f);
 const float loA=get("dLowA",0),miA=get("dMidA",0),hiA=get("dHighA",0);
 const float liA=get("dLimitA",-1),trA=get("dTransientA",0);
 const float thB=get("dThresholdB",-18),raB=get("dRatioB",2.2f);
 const float loB=get("dLowB",0),miB=get("dMidB",0),hiB=get("dHighB",0);
 const float liB=get("dLimitB",-1),trB=get("dTransientB",0);
 double sa=(t+seekA.load())*(ta?ta->rate:48000.0),sb=(t+seekB.load())*(tb?tb->rate:48000.0);
 for(int i=0;i<block;++i){
  deckBufferA.setSample(0,i,ta?readSample(ta->audio,0,sa+i*(ta->rate/rate)):0.0f);
  deckBufferA.setSample(1,i,ta?readSample(ta->audio,ta->audio.getNumChannels()>1?1:0,sa+i*(ta->rate/rate)):0.0f);
  deckBufferB.setSample(0,i,tb?readSample(tb->audio,0,sb+i*(tb->rate/rate)):0.0f);
  deckBufferB.setSample(1,i,tb?readSample(tb->audio,tb->audio.getNumChannels()>1?1:0,sb+i*(tb->rate/rate)):0.0f);
 }
 shifterA.process(deckBufferA); shifterB.process(deckBufferB);
 for(int i=0;i<out.getNumSamples();++i){
  float ga=gainA.getNextValue(),gb=gainB.getNextValue(),pa=panA.getNextValue(),pb=panB.getNextValue();
  const int sample=juce::jmin(i,block-1);
  float aL=deckBufferA.getSample(0,sample),aR=deckBufferA.getSample(1,sample);
  float bL=deckBufferB.getSample(0,sample),bR=deckBufferB.getSample(1,sample);
  if(dEnableA)processD(dStateA,aL,aR,rate,thA,raA,loA,miA,hiA,liA,trA,dAutoA);
  if(dEnableB)processD(dStateB,bL,bR,rate,thB,raB,loB,miB,hiB,liB,trB,dAutoB);
  const float al=std::cos((pa+1)*juce::MathConstants<float>::pi*.25f)*ga;
  const float ar=std::sin((pa+1)*juce::MathConstants<float>::pi*.25f)*ga;
  const float bl=std::cos((pb+1)*juce::MathConstants<float>::pi*.25f)*gb;
  const float br=std::sin((pb+1)*juce::MathConstants<float>::pi*.25f)*gb;
  float l=aL*al+bL*bl,r=aR*ar+bR*br;
  // Linked stereo safety limiter protects the host output from summed-deck clipping.
  const float peak=juce::jmax(std::abs(l),std::abs(r));
  const float limiterCoeff=float(std::exp(-1.0/(rate*(peak>masterLimiterEnvelope?0.0015:0.120))));
  masterLimiterEnvelope=limiterCoeff*masterLimiterEnvelope+(1.0f-limiterCoeff)*peak;
  const float limiterLevel=juce::jmax(peak,masterLimiterEnvelope);
  const float masterGain=limiterLevel>0.98f?0.98f/limiterLevel:1.0f;
  l*=masterGain;r*=masterGain;
  if(out.getNumChannels()==1)out.setSample(0,i,(l+r)*.5f);
  else{out.setSample(0,i,l);out.setSample(1,i,r);}
 }
}

std::shared_ptr<const HuntericeRecordsM1AudioProcessor::Track> HuntericeRecordsM1AudioProcessor::getTrack(int i)const{return i==0?std::atomic_load(&a):std::atomic_load(&b);}
void HuntericeRecordsM1AudioProcessor::loadTrackAsync(int i,const juce::File&f,std::function<void(bool,juce::String)>cb){imports.addJob(new M1Import(*this,i,f,std::move(cb)),true);}
bool HuntericeRecordsM1AudioProcessor::loadTrack(int i,const juce::File&f,juce::String&e){
 if(i<0||i>1||!f.existsAsFile()){e="File not found";return false;}
 juce::AudioFormatManager fm;fm.registerBasicFormats();std::unique_ptr<juce::AudioFormatReader>rd(fm.createReaderFor(f));
 if(!rd||rd->sampleRate<8000||rd->sampleRate>96000||rd->lengthInSamples<1){e="Unsupported audio or sample rate (8–96 kHz supported)";return false;}
 const int n=int(std::min<juce::int64>(rd->lengthInSamples,static_cast<juce::int64>(rd->sampleRate*300.0)));
 auto tr=std::make_shared<Track>();tr->audio.setSize(2,n);tr->audio.clear();tr->rate=rd->sampleRate;tr->path=f.getFullPathName();
 const bool stereo=rd->numChannels>1;
 if(!rd->read(&tr->audio,0,n,0,true,stereo)){e="Audio decode failed";return false;}
 if(!stereo)tr->audio.copyFrom(1,0,tr->audio,0,0,n);
 tr->peaks.resize(640);
 for(size_t p=0;p<tr->peaks.size();++p){
  const auto sampleCount=static_cast<size_t>(n);
  const int s=static_cast<int>(p*sampleCount/tr->peaks.size());
  const int z=juce::jmax(s+1,static_cast<int>((p+1)*sampleCount/tr->peaks.size()));
  float v=0.0f;
  for(int c=0;c<2;++c)for(int j=s;j<juce::jmin(z,n);++j)v=juce::jmax(v,std::abs(tr->audio.getSample(c,j)));
  tr->peaks[p]=v;
 }
 auto old=i==0?std::atomic_exchange(&a,tr):std::atomic_exchange(&b,tr);
 if(old){std::lock_guard<std::mutex>l(retiredMutex);retired.push_back(std::move(old));}
 (i==0?bpmA:bpmB).store(120.0);e.clear();return true;
}
void HuntericeRecordsM1AudioProcessor::matchKeyAsync(int deck,std::function<void(bool,juce::String)> cb){
 if(deck<0||deck>1){if(cb)cb(false,"Invalid deck.");return;}
 imports.addJob(new M1KeyMatch(*this,deck,std::move(cb)),true);
}
void HuntericeRecordsM1AudioProcessor::applyMatchKey(int deck,const m1::KeyResult& ka,const m1::KeyResult& kb){
 keyA.store(ka.tonic);keyB.store(kb.tonic);minorA.store(ka.minor);minorB.store(kb.minor);
 const auto& from=deck==0?ka:kb;const auto& to=deck==0?kb:ka;
 int shift=(to.tonic-from.tonic+12)%12;if(shift>6)shift-=12;
 (deck==0?pitchShiftA:pitchShiftB).store(static_cast<float>(shift));
}
juce::String HuntericeRecordsM1AudioProcessor::getDetectedKey(int deck)const{
 const int k=(deck==0?keyA:keyB).load();if(k<0)return "Not analysed";
 static const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
 return juce::String(names[k])+((deck==0?minorA:minorB).load()?" minor":" major");
}
float HuntericeRecordsM1AudioProcessor::getPitchShift(int deck)const{return(deck==0?pitchShiftA:pitchShiftB).load();}

void HuntericeRecordsM1AudioProcessor::adjustBpm(int i,double d){auto&v=i==0?bpmA:bpmB;v.store(juce::jlimit(60.0,200.0,v.load()+d));}
void HuntericeRecordsM1AudioProcessor::setBpm(int i,double v){(i==0?bpmA:bpmB).store(juce::jlimit(60.0,200.0,v));}
double HuntericeRecordsM1AudioProcessor::getBpm(int i)const{return(i==0?bpmA:bpmB).load();}
void HuntericeRecordsM1AudioProcessor::seek(int i,double s){(i==0?seekA:seekB).store(s-hostTime.load());}
double HuntericeRecordsM1AudioProcessor::position(int i)const{
 auto t=getTrack(i);if(!t||t->audio.getNumSamples()==0)return 0;
 const double d=t->audio.getNumSamples()/t->rate;
 return std::fmod(juce::jmax(0.0,hostTime.load()+(i==0?seekA:seekB).load()),d);
}
void HuntericeRecordsM1AudioProcessor::collectRetired(){
 std::lock_guard<std::mutex>l(retiredMutex);
 retired.erase(std::remove_if(retired.begin(),retired.end(),[](auto&p){return p.use_count()==1;}),retired.end());
}
void HuntericeRecordsM1AudioProcessor::getStateInformation(juce::MemoryBlock&d){
 auto s=parameters.copyState();auto x=getTrack(0),y=getTrack(1);
 s.setProperty("aPath",x?x->path:juce::String(),nullptr);s.setProperty("bPath",y?y->path:juce::String(),nullptr);
 s.setProperty("aBpm",bpmA.load(),nullptr);s.setProperty("bBpm",bpmB.load(),nullptr);
 if(auto xml=s.createXml())copyXmlToBinary(*xml,d);
}
void HuntericeRecordsM1AudioProcessor::restorePath(int i,juce::String p){if(p.isNotEmpty())loadTrackAsync(i,juce::File(p));}
void HuntericeRecordsM1AudioProcessor::setStateInformation(const void*d,int n){
 std::unique_ptr<juce::XmlElement>x(getXmlFromBinary(d,n));if(!x)return;
 auto s=juce::ValueTree::fromXml(*x);if(!s.isValid()||!s.hasType("M1_STATE"))return;
 auto ap=s.getProperty("aPath").toString(),bp=s.getProperty("bPath").toString();
 const double av=s.getProperty("aBpm",120.0),bv=s.getProperty("bBpm",120.0);
 for(auto*k:{"aPath","bPath","aBpm","bBpm"})s.removeProperty(k,nullptr);
 parameters.replaceState(s);bpmA.store(av);bpmB.store(bv);restorePath(0,ap);restorePath(1,bp);
}
juce::AudioProcessorEditor* HuntericeRecordsM1AudioProcessor::createEditor(){return new HuntericeRecordsM1AudioProcessorEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new HuntericeRecordsM1AudioProcessor();}

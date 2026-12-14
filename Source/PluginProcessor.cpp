#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>
namespace {
float readSample(const juce::AudioBuffer<float>& b,int c,double p) noexcept {
 int n=b.getNumSamples(); if(n<1)return 0; p=std::fmod(std::max(0.0,p),double(n)); int x=int(p),y=(x+1)%n,cx=juce::jlimit(0,b.getNumChannels()-1,c);float f=float(p-x);auto*d=b.getReadPointer(cx);float v=d[x]+(d[y]-d[x])*f;return std::isfinite(v)?v:0.0f;
}
double estimateBpm(const juce::AudioBuffer<float>& audio,double sampleRate) {
 const int hop=juce::jmax(1,static_cast<int>(sampleRate/100.0));
 const int frames=audio.getNumSamples()/hop;
 if(frames<300||audio.getNumChannels()<1)return 120.0;
 std::vector<float> onset(static_cast<size_t>(frames),0.0f);
 float previous=0.0f;
 for(int frame=0;frame<frames;++frame){
  const int begin=frame*hop,end=juce::jmin(audio.getNumSamples(),begin+hop);
  double energy=0.0;int count=0;
  for(int channel=0;channel<juce::jmin(2,audio.getNumChannels());++channel){
   const auto* data=audio.getReadPointer(channel);
   for(int sample=begin;sample<end;++sample){const double value=data[sample];energy+=value*value;++count;}
  }
  const float rms=count>0?static_cast<float>(std::sqrt(energy/count)):0.0f;
  onset[static_cast<size_t>(frame)]=juce::jmax(0.0f,rms-previous);
  previous=rms;
 }
 double bestScore=0.0;int bestLag=50;
 const int minLag=30,maxLag=100;
 for(int lag=minLag;lag<=maxLag;++lag){
  double cross=0.0,left=0.0,right=0.0;
  for(int i=lag;i<frames;++i){
   const double a=onset[static_cast<size_t>(i)],b=onset[static_cast<size_t>(i-lag)];
   cross+=a*b;left+=a*a;right+=b*b;
  }
  const double score=cross/std::sqrt(left*right+1.0e-18);
  if(score>bestScore){bestScore=score;bestLag=lag;}
 }
 const double bpm=6000.0/bestLag;
 return bestScore>0.015?juce::jlimit(60.0,200.0,bpm):120.0;
}
class M1Import final:public juce::ThreadPoolJob{
public:M1Import(HuntericeRecordsM1AudioProcessor&p,int i,juce::File f,std::function<void(bool,juce::String)> cb):ThreadPoolJob("M-1 import"),owner(p),index(i),file(std::move(f)),done(std::move(cb)){}
 JobStatus runJob() override {juce::String e;bool ok=owner.loadTrack(index,file,e);if(done){auto cb=done;juce::MessageManager::callAsync([cb,ok,e]{cb(ok,e);});}return jobHasFinished;}
private:HuntericeRecordsM1AudioProcessor&owner;int index;juce::File file;std::function<void(bool,juce::String)>done;
};
}
HuntericeRecordsM1AudioProcessor::HuntericeRecordsM1AudioProcessor():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),parameters(*this,nullptr,"M1_STATE",makeParameters()){}
HuntericeRecordsM1AudioProcessor::~HuntericeRecordsM1AudioProcessor(){imports.removeAllJobs(true,-1);}
juce::AudioProcessorValueTreeState::ParameterLayout HuntericeRecordsM1AudioProcessor::makeParameters(){
 using P=juce::AudioParameterFloat;juce::AudioProcessorValueTreeState::ParameterLayout p;
 p.add(std::make_unique<P>("mixA","Track A Mix",0.0f,1.0f,0.85f));p.add(std::make_unique<P>("panA","Track A Pan",-1.0f,1.0f,0.0f));
 p.add(std::make_unique<P>("mixB","Track B Mix",0.0f,1.0f,0.85f));p.add(std::make_unique<P>("panB","Track B Pan",-1.0f,1.0f,0.0f));
 p.add(std::make_unique<P>("color","Display Color",0.0f,1.0f,0.58f));p.add(std::make_unique<P>("scratch","Scratch",0.0f,1.0f,0.0f));return p;
}
void HuntericeRecordsM1AudioProcessor::prepareToPlay(double sr,int){rate=juce::jmax(8000.0,sr);fallbackTime=0;for(auto*s:{&gainA,&gainB,&panA,&panB})s->reset(rate,0.025);gainA.setCurrentAndTargetValue(.5f);gainB.setCurrentAndTargetValue(.5f);panA.setCurrentAndTargetValue(0);panB.setCurrentAndTargetValue(0);}
bool HuntericeRecordsM1AudioProcessor::isBusesLayoutSupported(const BusesLayout&l)const{auto o=l.getMainOutputChannelSet();return o==juce::AudioChannelSet::mono()||o==juce::AudioChannelSet::stereo();}
void HuntericeRecordsM1AudioProcessor::processBlock(juce::AudioBuffer<float>&out,juce::MidiBuffer&){
 juce::ScopedNoDenormals nd;out.clear();auto*ph=getPlayHead();if(!ph)return;auto pos=ph->getPosition();if(!pos||!pos->getIsPlaying()){fallbackTime=0;hostTime.store(0);return;}
 auto timeInSeconds=pos->getTimeInSeconds();double t=timeInSeconds.orFallback(fallbackTime);fallbackTime=t+out.getNumSamples()/rate;hostTime.store(t);
 auto ta=std::atomic_load(&a),tb=std::atomic_load(&b);if(!ta&&!tb)return;
 gainA.setTargetValue(std::pow(parameters.getRawParameterValue("mixA")->load(),2.0f)*.5f);gainB.setTargetValue(std::pow(parameters.getRawParameterValue("mixB")->load(),2.0f)*.5f);
 panA.setTargetValue(parameters.getRawParameterValue("panA")->load());panB.setTargetValue(parameters.getRawParameterValue("panB")->load());
 const double speedA=playbackRate(0),speedB=playbackRate(1); double sa=(t*speedA+seekA.load())*(ta?ta->rate:48000.0),sb=(t*speedB+seekB.load())*(tb?tb->rate:48000.0);
 for(int i=0;i<out.getNumSamples();++i){float ga=gainA.getNextValue(),gb=gainB.getNextValue(),pa=panA.getNextValue(),pb=panB.getNextValue();
 float al=std::cos((pa+1)*juce::MathConstants<float>::pi*.25f)*ga,ar=std::sin((pa+1)*juce::MathConstants<float>::pi*.25f)*ga;
 float bl=std::cos((pb+1)*juce::MathConstants<float>::pi*.25f)*gb,br=std::sin((pb+1)*juce::MathConstants<float>::pi*.25f)*gb;
 const double offsetA=static_cast<double>(i)*(ta?ta->rate/rate*speedA:0.0);
 const double offsetB=static_cast<double>(i)*(tb?tb->rate/rate*speedB:0.0);
 float l=(ta?readSample(ta->audio,0,sa+offsetA):0)*al+(tb?readSample(tb->audio,0,sb+offsetB):0)*bl;
 float r=(ta?readSample(ta->audio,ta->audio.getNumChannels()>1?1:0,sa+offsetA):0)*ar+(tb?readSample(tb->audio,tb->audio.getNumChannels()>1?1:0,sb+offsetB):0)*br;
 if(out.getNumChannels()==1)out.setSample(0,i,(l+r)*.5f);else{out.setSample(0,i,l);out.setSample(1,i,r);}}
}
std::shared_ptr<const HuntericeRecordsM1AudioProcessor::Track> HuntericeRecordsM1AudioProcessor::getTrack(int i)const{return i==0?std::atomic_load(&a):std::atomic_load(&b);}
void HuntericeRecordsM1AudioProcessor::loadTrackAsync(int i,const juce::File&f,std::function<void(bool,juce::String)>cb){imports.addJob(new M1Import(*this,i,f,std::move(cb)),true);}
bool HuntericeRecordsM1AudioProcessor::loadTrack(int i,const juce::File&f,juce::String&e){
 if(i<0||i>1||!f.existsAsFile()){e="File not found";return false;}juce::AudioFormatManager fm;fm.registerBasicFormats();std::unique_ptr<juce::AudioFormatReader>rd(fm.createReaderFor(f));
 if(!rd||rd->sampleRate<8000||rd->sampleRate>96000||rd->lengthInSamples<1){e="Unsupported audio or sample rate (8–96 kHz supported)";return false;}
 int n=int(std::min<juce::int64>(rd->lengthInSamples,static_cast<juce::int64>(rd->sampleRate*300.0)));auto tr=std::make_shared<Track>();tr->audio.setSize(2,n);tr->audio.clear();tr->rate=rd->sampleRate;tr->path=f.getFullPathName();
 bool stereo=rd->numChannels>1;if(!rd->read(&tr->audio,0,n,0,true,stereo)){e="Audio decode failed";return false;}if(!stereo)tr->audio.copyFrom(1,0,tr->audio,0,0,n);tr->sourceBpm=estimateBpm(tr->audio,tr->rate);
 tr->peaks.resize(640);for(size_t p=0;p<tr->peaks.size();++p){const auto sampleCount=static_cast<size_t>(n);int s=static_cast<int>(p*sampleCount/tr->peaks.size()),z=juce::jmax(s+1,static_cast<int>((p+1)*sampleCount/tr->peaks.size()));float v=0;for(int c=0;c<2;++c)for(int j=s;j<juce::jmin(z,n);++j)v=juce::jmax(v,std::abs(tr->audio.getSample(c,j)));tr->peaks[p]=v;}
 auto old=i==0?std::atomic_exchange(&a,tr):std::atomic_exchange(&b,tr);if(old){std::lock_guard<std::mutex>l(retiredMutex);retired.push_back(std::move(old));}(i==0?bpmA:bpmB).store(tr->sourceBpm);e.clear();return true;
}
void HuntericeRecordsM1AudioProcessor::adjustBpm(int i,double d){auto&v=i==0?bpmA:bpmB;v.store(juce::jlimit(60.0,200.0,v.load()+d));}
double HuntericeRecordsM1AudioProcessor::getBpm(int i)const{return i==1&&syncEnabled.load()?bpmA.load():(i==0?bpmA:bpmB).load();}
void HuntericeRecordsM1AudioProcessor::setSyncEnabled(bool enabled) noexcept{syncEnabled.store(enabled);}
bool HuntericeRecordsM1AudioProcessor::isSyncEnabled()const noexcept{return syncEnabled.load();}
double HuntericeRecordsM1AudioProcessor::playbackRate(int i)const noexcept{const auto track=getTrack(i);const double source=track?juce::jlimit(60.0,200.0,track->sourceBpm):120.0;const double target=(i==1&&syncEnabled.load())?bpmA.load():(i==0?bpmA:bpmB).load();return juce::jlimit(0.5,2.0,target/source);}
void HuntericeRecordsM1AudioProcessor::seek(int i,double s){const double speed=playbackRate(i);(i==0?seekA:seekB).store(s-hostTime.load()*speed);}
double HuntericeRecordsM1AudioProcessor::position(int i)const{auto t=getTrack(i);if(!t||t->audio.getNumSamples()==0)return 0;double d=t->audio.getNumSamples()/t->rate;return std::fmod(juce::jmax(0.0,hostTime.load()*playbackRate(i)+(i==0?seekA:seekB).load()),d);}
void HuntericeRecordsM1AudioProcessor::collectRetired(){std::lock_guard<std::mutex>l(retiredMutex);retired.erase(std::remove_if(retired.begin(),retired.end(),[](auto&p){return p.use_count()==1;}),retired.end());}
void HuntericeRecordsM1AudioProcessor::getStateInformation(juce::MemoryBlock&d){auto s=parameters.copyState();auto x=getTrack(0),y=getTrack(1);s.setProperty("aPath",x?x->path:juce::String(),nullptr);s.setProperty("bPath",y?y->path:juce::String(),nullptr);s.setProperty("aBpm",bpmA.load(),nullptr);s.setProperty("bBpm",bpmB.load(),nullptr);s.setProperty("syncEnabled",syncEnabled.load(),nullptr);if(auto xml=s.createXml())copyXmlToBinary(*xml,d);}
void HuntericeRecordsM1AudioProcessor::restorePath(int i,juce::String p){if(p.isNotEmpty())loadTrackAsync(i,juce::File(p));}
void HuntericeRecordsM1AudioProcessor::setStateInformation(const void*d,int n){std::unique_ptr<juce::XmlElement>x(getXmlFromBinary(d,n));if(!x)return;auto s=juce::ValueTree::fromXml(*x);if(!s.isValid()||!s.hasType("M1_STATE"))return;auto ap=s.getProperty("aPath").toString(),bp=s.getProperty("bPath").toString();double av=s.getProperty("aBpm",120.0),bv=s.getProperty("bBpm",120.0);bool sync=s.getProperty("syncEnabled",false);for(auto*k:{"aPath","bPath","aBpm","bBpm","syncEnabled"})s.removeProperty(k,nullptr);parameters.replaceState(s);bpmA.store(juce::jlimit(60.0,200.0,av));bpmB.store(juce::jlimit(60.0,200.0,bv));syncEnabled.store(sync);restorePath(0,ap);restorePath(1,bp);}
juce::AudioProcessorEditor* HuntericeRecordsM1AudioProcessor::createEditor(){return new HuntericeRecordsM1AudioProcessorEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new HuntericeRecordsM1AudioProcessor();}

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ScratchPlayback.h"
#include "DurationAlignment.h"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <limits>
#include <vector>

namespace {
float readSample(const juce::AudioBuffer<float>& b,int channel,double position,bool loop,bool scratch=false) noexcept {
 if(scratch)return m1::scratch::readCubicSample(b,channel,position,loop);
 const int count=b.getNumSamples();
 if(count<=0||channel<0||channel>=b.getNumChannels()||!std::isfinite(position))return 0.0f;
 if(loop)return m1::scratch::readWrappedSample(b,channel,position);
 if(position<0.0||position>=static_cast<double>(count))return 0.0f;
 const int first=static_cast<int>(position), second=juce::jmin(first+1,count-1);
 const float fraction=static_cast<float>(position-static_cast<double>(first));
 return b.getSample(channel,first)+(b.getSample(channel,second)-b.getSample(channel,first))*fraction;
}
class M1Import final:public juce::ThreadPoolJob{
public:
 M1Import(HuntericeRecordsM1AudioProcessor&p,int i,juce::File f,std::uint64_t revision,std::function<void(bool,juce::String)> cb)
  :ThreadPoolJob("M-1 import"),owner(p),index(i),file(std::move(f)),deckRevision(revision),done(std::move(cb)){}
 JobStatus runJob() override {
  juce::String e;
  const bool ok=!shouldExit()&&owner.loadTrack(index,file,e,[this]{return shouldExit()||owner.getTrackRevision(index)!=deckRevision;});
  if(!ok&&e.isEmpty())e="Import cancelled.";
  if(done){auto cb=done;juce::MessageManager::callAsync([cb,ok,e]{cb(ok,e);});}
  return jobHasFinished;
 }
private:
 HuntericeRecordsM1AudioProcessor&owner;int index;juce::File file;std::uint64_t deckRevision;std::function<void(bool,juce::String)>done;
};
}

class M1StemImport final : public juce::ThreadPoolJob {
public:
 M1StemImport(HuntericeRecordsM1AudioProcessor& p,int deck,juce::File folder,std::shared_ptr<const HuntericeRecordsM1AudioProcessor::Track> source,std::function<void(bool,juce::String)> cb)
  :ThreadPoolJob("M-1 load separated stems"),owner(p),index(deck),directory(std::move(folder)),expectedSource(std::move(source)),done(std::move(cb)){}
 JobStatus runJob() override {
  static const char* names[]={"drums","bass","other","vocals"};
  auto set=std::make_shared<HuntericeRecordsM1AudioProcessor::StemSet>();
  set->directory=directory.getFullPathName();
  juce::AudioFormatManager formats;formats.registerBasicFormats();juce::String error;
  for(int i=0;i<4;++i){
   if(shouldExit()){error="Stem import cancelled.";break;}
   auto file=directory.getChildFile(juce::String(names[i])+".wav");
   std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
   if(!reader){error="Could not read stem: "+file.getFileName();break;}
   if(reader->sampleRate<8000.0||reader->sampleRate>192000.0||reader->lengthInSamples<1||reader->lengthInSamples>std::numeric_limits<int>::max()){error="Invalid stem format: "+file.getFileName();break;}
   if(i==0){
    set->rate=reader->sampleRate;
    set->samples=static_cast<int>(reader->lengthInSamples);
    // Keep stem decoding bounded: four stereo float buffers can otherwise
    // consume hundreds of MiB and destabilise a DAW on long source material.
    constexpr std::uint64_t maxStemBytes=448ull*1024ull*1024ull;
    const auto requiredBytes=static_cast<std::uint64_t>(set->samples)
        *4ull /* stems */ *2ull /* stereo */ *sizeof(float);
    if(requiredBytes>maxStemBytes){
     error="Stem set exceeds the 448 MiB in-memory playback limit. Use a shorter source track.";
     break;
    }
   }else if(std::abs(reader->sampleRate-set->rate)>0.01||std::abs(static_cast<double>(reader->lengthInSamples-set->samples))>2.0){error="Stem files do not have matching sample rates and lengths.";break;}
   auto& buffer=set->audio[static_cast<size_t>(i)];buffer.setSize(2,set->samples);buffer.clear();
   const bool stereo=reader->numChannels>1;
   if(!reader->read(&buffer,0,set->samples,0,true,stereo)){error="Could not decode stem: "+file.getFileName();break;}
   if(shouldExit()){error="Stem import cancelled.";break;}
   if(!stereo)buffer.copyFrom(1,0,buffer,0,0,set->samples);
  }
  // A stem set must match the source deck timeline, not only match itself.
  // Demucs may resample, so compare durations rather than sample rates.
  if(error.isEmpty()&&expectedSource&&set->rate>0.0){
   const double sourceDuration=static_cast<double>(expectedSource->audio.getNumSamples())/expectedSource->rate;
   const double stemDuration=static_cast<double>(set->samples)/set->rate;
   if(std::abs(stemDuration-sourceDuration)>0.1)
    error="Stem duration does not match the selected deck source (difference exceeds 100 ms).";
  }
  const auto currentTrack=owner.getTrack(index);
  if(error.isEmpty()&&(!currentTrack||currentTrack!=expectedSource))
   error="The deck source changed while stems were loading; the stale stem set was discarded.";
  const bool ok=error.isEmpty();
  if(ok)owner.installStemSet(index,std::move(set));
  if(done){auto cb=done;juce::MessageManager::callAsync([cb,ok,error]{cb(ok,error);});}
  return jobHasFinished;
 }
private:
 HuntericeRecordsM1AudioProcessor& owner;int index;juce::File directory;std::shared_ptr<const HuntericeRecordsM1AudioProcessor::Track> expectedSource;std::function<void(bool,juce::String)> done;
};

class M1KeyMatch final : public juce::ThreadPoolJob {
public:
 M1KeyMatch(HuntericeRecordsM1AudioProcessor& p,int deck,std::function<void(bool,juce::String)> cb) : ThreadPoolJob("M-1 Match Key"),owner(p),sourceDeck(deck),done(std::move(cb)) {}
 JobStatus runJob() override {
  auto a=owner.getTrack(0), b=owner.getTrack(1);
  if(!a||!b){finish(false,"Load both decks before using Match Key.");return jobHasFinished;}
  auto ka=m1::detectKey(a->audio,a->rate);
  if(shouldExit())return jobHasFinished;
  auto kb=m1::detectKey(b->audio,b->rate);
  if(shouldExit())return jobHasFinished;
  if(ka.tonic<0||kb.tonic<0){finish(false,"Could not detect a stable musical key. Try a longer tonal section.");return jobHasFinished;}
  // Analysis runs off the audio thread. Do not apply a result if either
  // deck was replaced while the key detector was working.
  if(shouldExit())return jobHasFinished;
  if(owner.getTrack(0)!=a||owner.getTrack(1)!=b){
   finish(false,"A deck changed during Match Key analysis; the stale result was discarded.");
   return jobHasFinished;
  }
  const auto& from=sourceDeck==0?ka:kb; const auto& to=sourceDeck==0?kb:ka;
  const int shift=m1::findBestMatchShift(from,to);
  owner.applyMatchKey(sourceDeck,ka,kb);
  finish(true,juce::String(sourceDeck==0?"Deck A: ":"Deck B: ")+from.name()+" -> "+to.name()+" (best tonal fit: "+(shift>=0?"+":"")+juce::String(shift)+" semitones)");
  return jobHasFinished;
 }
private:
 void finish(bool ok,juce::String message){if(done){auto cb=done;juce::MessageManager::callAsync([cb,ok,message]{cb(ok,message);});}}
 HuntericeRecordsM1AudioProcessor& owner; int sourceDeck; std::function<void(bool,juce::String)> done;
};

class M1DUJob final : public juce::ThreadPoolJob {
public:
 M1DUJob(HuntericeRecordsM1AudioProcessor& p,int deck,juce::File modelDirectory,
         juce::File outputDirectory,std::function<void(bool,juce::String)> callback)
  :ThreadPoolJob("M-1 offline DU separation"),owner(p),sourceDeck(deck),
   modelDir(std::move(modelDirectory)),outputDir(std::move(outputDirectory)),
   done(std::move(callback)) {}

 JobStatus runJob() override {
  juce::File temporaryRoot;
  auto finish=[this](bool ok,juce::String message){
   if(done){auto callback=done;juce::MessageManager::callAsync([callback,ok,message]{callback(ok,message);});}
  };
  if(shouldExit()){finish(false,"DU separation cancelled.");return jobHasFinished;}
  auto source=owner.getTrack(sourceDeck);
  if(!source){finish(false,"Load audio into the selected deck before running DU.");return jobHasFinished;}
  if(!modelDir.isDirectory()){finish(false,"Select the local htdemucs model folder first.");return jobHasFinished;}
  if(!outputDir.isDirectory()&&!outputDir.createDirectory()){
   finish(false,"Could not create the selected stems output folder.");return jobHasFinished;
  }

  temporaryRoot=juce::File::getSpecialLocation(juce::File::tempDirectory)
      .getChildFile("Hunterice-M1-DU-"+juce::Uuid().toString());
  if(!temporaryRoot.createDirectory()){
   finish(false,"Could not create a temporary DU working folder.");return jobHasFinished;
  }
  auto cleanup=[&temporaryRoot]{if(temporaryRoot.exists())temporaryRoot.deleteRecursively();};
  if(shouldExit()){cleanup();finish(false,"DU separation cancelled.");return jobHasFinished;}
  const auto script=temporaryRoot.getChildFile("m1_du.py");
  auto sourceName=juce::File(source->path).getFileNameWithoutExtension();
  if(sourceName.isEmpty())sourceName="source";
  sourceName+="_Deck_"+(sourceDeck==0?juce::String("A"):juce::String("B"));
  const auto input=temporaryRoot.getChildFile(sourceName+".wav");
  if(!script.replaceWithData(M1Assets::m1_du_py,static_cast<size_t>(M1Assets::m1_du_pySize))){
   cleanup();finish(false,"Could not prepare the embedded DU helper.");return jobHasFinished;
  }

  juce::WavAudioFormat wavFormat;
  auto fileStream=std::make_unique<juce::FileOutputStream>(input);
  if(!fileStream->openedOk()){
   cleanup();finish(false,"Could not create the temporary source WAV.");return jobHasFinished;
  }
  std::unique_ptr<juce::OutputStream> stream(std::move(fileStream));
  auto writer=wavFormat.createWriterFor(
      stream,juce::AudioFormatWriterOptions{}
                 .withSampleRate(source->rate)
                 .withNumChannels(2)
                 .withBitsPerSample(24));
  if(!writer){
   cleanup();finish(false,"Could not initialise the temporary WAV writer.");return jobHasFinished;
  }
  if(shouldExit()){writer.reset();cleanup();finish(false,"DU separation cancelled.");return jobHasFinished;}
  const int sampleCount=source->audio.getNumSamples();
  const bool written=writer->writeFromAudioSampleBuffer(source->audio,0,sampleCount);
  writer.reset();
  if(!written||!input.existsAsFile()||input.getSize()<=44){
   cleanup();finish(false,"Could not export the loaded deck to a temporary WAV.");return jobHasFinished;
  }
  if(shouldExit()){cleanup();finish(false,"DU separation cancelled.");return jobHasFinished;}

  // Resolve a usable Python 3 interpreter instead of assuming one command name.
  // M1_PYTHON allows users with a custom/portable installation to override PATH.
  std::vector<juce::StringArray> pythonCandidates;
  const auto configuredPython=juce::SystemStats::getEnvironmentVariable("M1_PYTHON",{}).trim();
  if(configuredPython.isNotEmpty()){
   juce::StringArray configured;configured.add(configuredPython);
   pythonCandidates.push_back(configured);
  }
#if JUCE_WINDOWS
  juce::StringArray pyLauncher;pyLauncher.add("py");pyLauncher.add("-3");
  pythonCandidates.push_back(pyLauncher);
  juce::StringArray python;python.add("python");pythonCandidates.push_back(python);
  juce::StringArray python3;python3.add("python3");pythonCandidates.push_back(python3);
#else
  juce::StringArray python3;python3.add("python3");pythonCandidates.push_back(python3);
  juce::StringArray python;python.add("python");pythonCandidates.push_back(python);
#endif
  juce::StringArray pythonCommand;
  for(const auto& candidate:pythonCandidates){
   auto probeArguments=candidate;
   probeArguments.add("--version");
   juce::ChildProcess probe;
   if(!probe.start(probeArguments,0))continue;
   const bool probeFinished=probe.waitForProcessToFinish(3000);
   if(probeFinished&&probe.getExitCode()==0){
    pythonCommand=candidate;
    break;
   }
   // The probe only runs --version; stop it only if an unusual wrapper hangs.
   if(!probeFinished)probe.kill();
  }
  if(pythonCommand.isEmpty()){
   cleanup();
   finish(false,"Python 3 was not found. Install Python 3 and add it to PATH, or set M1_PYTHON to its executable path.");
   return jobHasFinished;
  }
  juce::StringArray arguments;
  for(const auto& part:pythonCommand)arguments.add(part);
  arguments.add(script.getFullPathName());
  arguments.add("--input");arguments.add(input.getFullPathName());
  arguments.add("--output");arguments.add(outputDir.getFullPathName());
  arguments.add("--model-dir");arguments.add(modelDir.getFullPathName());
  const auto logFile=temporaryRoot.getChildFile("du-process.log");
  arguments.add("--log-file");arguments.add(logFile.getFullPathName());
  const auto cancelFile=temporaryRoot.getChildFile("du-cancel.request");
  arguments.add("--cancel-file");arguments.add(cancelFile.getFullPathName());
  juce::ChildProcess process;
  // Do not create stdout/stderr pipes here. JUCE's blocking wait does not
  // drain them, so a verbose child can fill the OS pipe and deadlock.
  // The helper writes actionable failures to a private log file instead.
  if(!process.start(arguments,0)){
   cleanup();finish(false,"Could not start Python. Install Python and Demucs in PATH.");return jobHasFinished;
  }
  // Poll with a short interval so ThreadPool::removeAllJobs(true, ...) can
  // request cancellation without imposing a maximum runtime on normal DU work.
  bool processFinished=false;
  while(!shouldExit()){
   if(process.waitForProcessToFinish(200)){processFinished=true;break;}
  }
  if(shouldExit()){
   // Ask the Python supervisor to terminate Demucs and its entire process tree.
   // Killing only Python could otherwise leave a CPU-heavy Demucs child alive.
   cancelFile.replaceWithText("cancel");
   process.waitForProcessToFinish(-1);
   cleanup();
   finish(false,"DU separation cancelled.");
   return jobHasFinished;
  }
  if(!processFinished){
   cleanup();finish(false,"DU process did not finish cleanly.");return jobHasFinished;
  }
  const auto exitCode=process.getExitCode();
  const juce::String processOutput=logFile.existsAsFile()?logFile.loadFileAsString():juce::String();
  cleanup();
  if(exitCode!=0){
   auto details=processOutput.trim();
   if(details.isEmpty())details="Demucs returned exit code "+juce::String(exitCode)+".";
   finish(false,details.substring(0,1200));
   return jobHasFinished;
  }

  if(shouldExit()){
   const auto cancelledFolder=outputDir.getChildFile(sourceName);
   if(cancelledFolder.isDirectory())cancelledFolder.deleteRecursively();
   finish(false,"DU separation cancelled.");
   return jobHasFinished;
  }
  const auto resultFolder=outputDir.getChildFile(sourceName);
  if(owner.getTrack(sourceDeck)!=source){
   // This folder can only have been created by this job: the helper refuses
   // to overwrite an existing destination. Remove stale output rather than
   // allowing it to be attached to a replacement track.
   if(resultFolder.isDirectory())resultFolder.deleteRecursively();
   finish(false,"Deck source changed during DU separation; stale results were discarded.");
   return jobHasFinished;
  }
  const bool complete=resultFolder.getChildFile("drums.wav").existsAsFile()
      &&resultFolder.getChildFile("bass.wav").existsAsFile()
      &&resultFolder.getChildFile("other.wav").existsAsFile()
      &&resultFolder.getChildFile("vocals.wav").existsAsFile()
      &&resultFolder.getChildFile("manifest.json").existsAsFile();
  if(!complete){
   finish(false,"DU returned success but the four expected stem files were not found.");
   return jobHasFinished;
  }
  finish(true,"DU finished offline: drums, bass, other and vocals saved to "+resultFolder.getFullPathName());
  return jobHasFinished;
 }
private:
 HuntericeRecordsM1AudioProcessor& owner;
 int sourceDeck;
 juce::File modelDir,outputDir;
 std::function<void(bool,juce::String)> done;
};


class M1StemExportJob final : public juce::ThreadPoolJob {
public:
 M1StemExportJob(HuntericeRecordsM1AudioProcessor& p,int deck,juce::File folder,
                 std::function<void(bool,juce::String)> callback)
  :ThreadPoolJob("M-1 processed stem export"),owner(p),sourceDeck(deck),
   outputDirectory(std::move(folder)),done(std::move(callback)) {}
 JobStatus runJob() override {
  auto finish=[this](bool ok,juce::String message){
   if(done){auto cb=done;juce::MessageManager::callAsync([cb,ok,message]{cb(ok,message);});}
  };
  if(shouldExit()){finish(false,"Stem export cancelled.");return jobHasFinished;}
  const auto source=owner.getTrack(sourceDeck);
  const auto stems=owner.getStemSet(sourceDeck);
  if(!source||!stems){finish(false,"Run DU and load its four stems before exporting.");return jobHasFinished;}
  if(owner.getTrack(sourceDeck)!=source){finish(false,"Deck source changed before export.");return jobHasFinished;}
  if(!outputDirectory.isDirectory()&&!outputDirectory.createDirectory()){
   finish(false,"Could not create the processed-stem export folder.");return jobHasFinished;
  }
  const juce::String suffix=sourceDeck==0?"A":"B";
  auto targetFolder=outputDirectory.getChildFile("M-1 Deck "+suffix+" Processed");
  if(!targetFolder.isDirectory()&&!targetFolder.createDirectory()){
   finish(false,"Could not create the Deck "+suffix+" export folder.");return jobHasFinished;
  }
  const auto parameter=[this](const juce::String& id,float fallback){
   const auto* p=owner.parameters.getRawParameterValue(id);
   return p?p->load(std::memory_order_relaxed):fallback;
  };
  const juce::String deckSuffix=suffix;
  const bool dEnabled=parameter("dEnable"+deckSuffix,0.0f)>0.5f;
  const bool dAuto=parameter("dAuto"+deckSuffix,1.0f)>0.5f;
  const float threshold=parameter("dThreshold"+deckSuffix,-18.0f);
  const float ratio=parameter("dRatio"+deckSuffix,2.2f);
  const float low=parameter("dLow"+deckSuffix,0.0f);
  const float mid=parameter("dMid"+deckSuffix,0.0f);
  const float high=parameter("dHigh"+deckSuffix,0.0f);
  const float ceiling=parameter("dLimit"+deckSuffix,-1.0f);
  const float transient=parameter("dTransient"+deckSuffix,0.0f);
  const float colour=parameter("color",0.0f);
  const float mix=parameter("mix"+deckSuffix,0.85f);
  const float pan=parameter("pan"+deckSuffix,0.0f);
  const float deckGain=std::pow(mix,2.0f)*0.5f;
  const float panL=std::cos((pan+1.0f)*juce::MathConstants<float>::pi*0.25f)*deckGain;
  const float panR=std::sin((pan+1.0f)*juce::MathConstants<float>::pi*0.25f)*deckGain;
  const double speed=juce::jlimit(0.25,4.0,owner.getPlaybackRatio(sourceDeck));
  const float semitones=juce::jlimit(-24.0f,24.0f,owner.getPitchShift(sourceDeck)-static_cast<float>(12.0*std::log2(speed)));
  const double renderRate=stems->rate;
  const bool soloExists=[&]{
   for(int i=0;i<4;++i){
    const juce::String stemNames[]={"Drums","Bass","Other","Vocals"};
    if(parameter("stemSolo"+stemNames[i]+deckSuffix,0.0f)>0.5f)return true;
   }
   return false;
  }();
  const juce::String stemNames[]={"Drums","Bass","Other","Vocals"};
  juce::WavAudioFormat wav;
  for(int stem=0;stem<4;++stem){
   if(shouldExit()){finish(false,"Stem export cancelled.");return jobHasFinished;}
   const juce::String stemName=stemNames[stem];
   const float stemGain=parameter("stem"+stemName+deckSuffix,1.0f);
   const bool muted=parameter("stemMute"+stemName+deckSuffix,0.0f)>0.5f;
   const bool solo=parameter("stemSolo"+stemName+deckSuffix,0.0f)>0.5f;
   const bool enabled=!muted&&(!soloExists||solo);
   auto finalFile=targetFolder.getChildFile("Deck_"+suffix+"_"+stemName+"_Processed.wav");
   auto tempFile=targetFolder.getChildFile(finalFile.getFileNameWithoutExtension()+".partial.wav");
   tempFile.deleteFile();
   auto stream=std::make_unique<juce::FileOutputStream>(tempFile);
   if(!stream->openedOk()){finish(false,"Could not create "+tempFile.getFileName());return jobHasFinished;}
   std::unique_ptr<juce::OutputStream> outputStream(std::move(stream));
   auto writer=wav.createWriterFor(outputStream,
       juce::AudioFormatWriterOptions{}.withSampleRate(renderRate).withNumChannels(2).withBitsPerSample(24));
   if(!writer){finish(false,"Could not initialise WAV writer for "+stemName);return jobHasFinished;}
   const int inputSamples=stems->samples;
   const auto outputSamples64=static_cast<juce::int64>(std::ceil(static_cast<double>(inputSamples)/speed));
   if(outputSamples64<1||outputSamples64>std::numeric_limits<int>::max()){
    writer.reset();tempFile.deleteFile();finish(false,"Processed stem duration is outside the supported export range.");return jobHasFinished;
   }
   const int outputSamples=static_cast<int>(outputSamples64);
   m1::PitchShifter shifter;
   shifter.prepare(renderRate,1024);
   shifter.setSemitones(semitones);
   HuntericeRecordsM1AudioProcessor::DState dState;
   juce::AudioBuffer<float> block(2,1024);
   int position=0;
   while(position<outputSamples){
    if(shouldExit()){writer.reset();tempFile.deleteFile();finish(false,"Stem export cancelled.");return jobHasFinished;}
    const int count=juce::jmin(1024,outputSamples-position);
    block.clear(0,0,count);block.clear(1,0,count);
    for(int n=0;n<count;++n){
     const double sourcePosition=static_cast<double>(position+n)*speed;
     float l=enabled?readSample(stems->audio[static_cast<size_t>(stem)],0,sourcePosition,false)*stemGain:0.0f;
     float r=enabled?readSample(stems->audio[static_cast<size_t>(stem)],1,sourcePosition,false)*stemGain:0.0f;
     block.setSample(0,n,l);block.setSample(1,n,r);
    }
    shifter.process(block,count);
    for(int n=0;n<count;++n){
     float l=block.getSample(0,n),r=block.getSample(1,n);
     if(dEnabled)HuntericeRecordsM1AudioProcessor::processD(dState,l,r,renderRate,threshold,ratio,low,mid,high,ceiling,transient,dAuto);
     if(colour>0.0001f){
      const float drive=1.0f+colour*2.8f,norm=1.0f/drive;
      l+=(std::tanh(l*drive)*norm-l)*colour;
      r+=(std::tanh(r*drive)*norm-r)*colour;
     }
     block.setSample(0,n,l*panL);
     block.setSample(1,n,r*panR);
    }
    if(!writer->writeFromAudioSampleBuffer(block,0,count)){
     writer.reset();tempFile.deleteFile();finish(false,"Could not write processed "+stemName+" WAV.");return jobHasFinished;
    }
    position+=count;
   }
   writer.reset();
   if(!tempFile.existsAsFile()||tempFile.getSize()<=44){
    tempFile.deleteFile();finish(false,"Processed "+stemName+" WAV is empty.");return jobHasFinished;
   }
   finalFile.deleteFile();
   if(!tempFile.moveFileTo(finalFile)){
    tempFile.deleteFile();finish(false,"Could not finalise "+stemName+" WAV.");return jobHasFinished;
   }
  }
  if(owner.getTrack(sourceDeck)!=source||owner.getStemSet(sourceDeck)!=stems){
   finish(false,"Deck changed during export; generated files were kept but are marked stale.");return jobHasFinished;
  }
  finish(true,"Processed four stems exported to: "+targetFolder.getFullPathName());
  return jobHasFinished;
 }
private:
 HuntericeRecordsM1AudioProcessor& owner;
 int sourceDeck;
 juce::File outputDirectory;
 std::function<void(bool,juce::String)> done;
};

HuntericeRecordsM1AudioProcessor::HuntericeRecordsM1AudioProcessor()
 :AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
  parameters(*this,nullptr,"M1_STATE",makeParameters())
{
 const auto cache=[this](const juce::String& id){return parameters.getRawParameterValue(id);};
 for(int deck=0;deck<2;++deck){
  const juce::String suffix=deck==0?"A":"B";
  const char* stemNames[]={"Drums","Bass","Other","Vocals"};
  for(int stem=0;stem<4;++stem){
   const juce::String name(stemNames[stem]);
   stemGainParams[static_cast<size_t>(deck)][static_cast<size_t>(stem)]=cache("stem"+name+suffix);
   stemMuteParams[static_cast<size_t>(deck)][static_cast<size_t>(stem)]=cache("stemMute"+name+suffix);
   stemSoloParams[static_cast<size_t>(deck)][static_cast<size_t>(stem)]=cache("stemSolo"+name+suffix);
  }
  auto& d=deckDParams[static_cast<size_t>(deck)];
  d[0]=cache("dEnable"+suffix); d[1]=cache("dAuto"+suffix);
  d[2]=cache("dThreshold"+suffix); d[3]=cache("dRatio"+suffix);
  d[4]=cache("dLow"+suffix); d[5]=cache("dMid"+suffix);
  d[6]=cache("dHigh"+suffix); d[7]=cache("dLimit"+suffix);
  d[8]=cache("dTransient"+suffix);
  mixParams[static_cast<size_t>(deck)]=cache("mix"+suffix);
  panParams[static_cast<size_t>(deck)]=cache("pan"+suffix);
 }
 colorParam=cache("color");
 callbackGate=std::make_shared<CallbackGate>();
 callbackGate->owner=this;
}
HuntericeRecordsM1AudioProcessor::~HuntericeRecordsM1AudioProcessor(){
 // Block queued restore callbacks before waiting for workers. A callback that
 // already entered the gate finishes first; later callbacks see a null owner.
 if(callbackGate){std::lock_guard<std::mutex> lock(callbackGate->mutex);callbackGate->owner=nullptr;}
 duJobs.removeAllJobs(true,-1);
 imports.removeAllJobs(true,-1);
}

juce::AudioProcessorValueTreeState::ParameterLayout HuntericeRecordsM1AudioProcessor::makeParameters(){
 using P=juce::AudioParameterFloat;
 juce::AudioProcessorValueTreeState::ParameterLayout p;
 p.add(std::make_unique<P>("mixA","Track A Mix",0.0f,1.0f,0.85f));
 p.add(std::make_unique<P>("panA","Track A Pan",-1.0f,1.0f,0.0f));
 p.add(std::make_unique<P>("mixB","Track B Mix",0.0f,1.0f,0.85f));
 p.add(std::make_unique<P>("panB","Track B Pan",-1.0f,1.0f,0.0f));
 p.add(std::make_unique<P>("color","Color Tone",0.0f,1.0f,0.0f));
 p.add(std::make_unique<P>("scratch","Scratch",0.0f,1.0f,0.0f));
 for(const auto& deck : {juce::String("A"),juce::String("B")})
  for(const auto* stem : {"Drums","Bass","Other","Vocals"}){
   p.add(std::make_unique<P>("stem"+juce::String(stem)+deck,"Stem "+juce::String(stem)+" "+deck,0.0f,1.0f,1.0f));
   p.add(std::make_unique<juce::AudioParameterBool>("stemMute"+juce::String(stem)+deck,"Mute "+juce::String(stem)+" "+deck,false));
   p.add(std::make_unique<juce::AudioParameterBool>("stemSolo"+juce::String(stem)+deck,"Solo "+juce::String(stem)+" "+deck,false));
  }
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
 for(auto*s:{&gainA,&gainB,&panA,&panB,&colorA,&colorB})s->reset(rate,0.025);
 transitionFadeA.reset(rate,0.008);transitionFadeB.reset(rate,0.008);
 transitionFadeA.setCurrentAndTargetValue(1.0f);transitionFadeB.setCurrentAndTargetValue(1.0f);
 audioRevisionA=deckRevisionA.load(std::memory_order_relaxed);
 audioRevisionB=deckRevisionB.load(std::memory_order_relaxed);
 gainA.setCurrentAndTargetValue(.5f);gainB.setCurrentAndTargetValue(.5f);
 colorA.setCurrentAndTargetValue(0.0f);colorB.setCurrentAndTargetValue(0.0f);
 panA.setCurrentAndTargetValue(0);panB.setCurrentAndTargetValue(0);
 for(auto& level:stemLevelA){level.reset(rate,0.012);level.setCurrentAndTargetValue(1.0f);}
 for(auto& level:stemLevelB){level.reset(rate,0.012);level.setCurrentAndTargetValue(1.0f);}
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

void HuntericeRecordsM1AudioProcessor::processBlock(juce::AudioBuffer<float>& out, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    out.clear();
    auto* hostPlayHead = getPlayHead();
    const auto position = hostPlayHead != nullptr ? hostPlayHead->getPosition()
                                               : juce::Optional<juce::AudioPlayHead::PositionInfo>{};
    // M-1 owns its BPM clock. The DAW supplies transport position only;
    // host tempo must not alter deck playback or scratch sensitivity.
    hostBpmAvailable.store(false, std::memory_order_release);
    if (!position || !position->getIsPlaying()) {
        // Clear delay-line history once when transport stops. This prevents
        // stale pre-stop audio from leaking into the next playback start.
        if (wasPlaying) {
            shifterA.reset();
            shifterB.reset();
            dStateA = DState{};
            dStateB = DState{};
            masterLimiterEnvelope = 0.0f;
        }
        wasPlaying = false;
        hasPreviousTransport = false;
        fallbackTime = 0.0;
        hostTime.store(0.0);
        return;
    }

    const double reportedTransportTime = position->getTimeInSeconds().orFallback(fallbackTime);
    const double transportTime = m1::scratch::sanitizeTransportTime(reportedTransportTime, fallbackTime);
    const double blockDuration = static_cast<double>(out.getNumSamples()) / rate;
    const double expectedTransportTime = transportTime + blockDuration;
    // A seek, loop wrap, or host reposition is a discontinuity. Reset the
    // pitch-shifter delay lines so audio from the old location cannot bleed
    // into the newly selected position.
    const double discontinuityTolerance = juce::jmax(0.05, blockDuration * 2.0);
    const bool transportDiscontinuity = !wasPlaying || !hasPreviousTransport
        || m1::scratch::isTransportDiscontinuity(
            transportTime, expectedNextTransportTime, discontinuityTolerance);
    if (transportDiscontinuity) {
        shifterA.reset();
        shifterB.reset();
        dStateA = DState{};
        dStateB = DState{};
        m1::scratch::beginFadeIn(transitionFadeA);
        m1::scratch::beginFadeIn(transitionFadeB);
        audioRevisionA=deckRevisionA.load(std::memory_order_acquire);
        audioRevisionB=deckRevisionB.load(std::memory_order_acquire);
        masterLimiterEnvelope = 0.0f;
    } else {
        const auto revisionA=deckRevisionA.load(std::memory_order_acquire);
        if(revisionA!=audioRevisionA){
            audioRevisionA=revisionA;
            shifterA.reset();
            dStateA=DState{};
            m1::scratch::beginFadeIn(transitionFadeA);
        }
        const auto revisionB=deckRevisionB.load(std::memory_order_acquire);
        if(revisionB!=audioRevisionB){
            audioRevisionB=revisionB;
            shifterB.reset();
            dStateB=DState{};
            m1::scratch::beginFadeIn(transitionFadeB);
        }
    }
    wasPlaying = true;
    hasPreviousTransport = true;
    expectedNextTransportTime = expectedTransportTime;
    fallbackTime = expectedTransportTime;
    // Publish the transport time at the end of this block. UI seek/BPM/Scratch
    // updates are then anchored to the position the host will report for the
    // next block, avoiding a one-block jump when a gesture ends between blocks.
    hostTime.store(expectedTransportTime);
    const auto trackA = std::atomic_load(&a);
    const auto trackB = std::atomic_load(&b);
    const auto stemSetA = std::atomic_load(&stemsA);
    const auto stemSetB = std::atomic_load(&stemsB);
    if (!trackA && !trackB) return;
    float stemGainA[4]{},stemGainB[4]{}; bool stemMuteA[4]{},stemMuteB[4]{},stemSoloA[4]{},stemSoloB[4]{};
    for(int st=0;st<4;++st){
     const auto index=static_cast<size_t>(st);
     const auto* ga=stemGainParams[0][index]; const auto* gb=stemGainParams[1][index];
     const auto* ma=stemMuteParams[0][index]; const auto* mb=stemMuteParams[1][index];
     const auto* sa=stemSoloParams[0][index]; const auto* sb=stemSoloParams[1][index];
     stemGainA[st]=ga?ga->load(std::memory_order_relaxed):1.0f;
     stemGainB[st]=gb?gb->load(std::memory_order_relaxed):1.0f;
     stemMuteA[st]=ma&&ma->load(std::memory_order_relaxed)>0.5f;
     stemMuteB[st]=mb&&mb->load(std::memory_order_relaxed)>0.5f;
     stemSoloA[st]=sa&&sa->load(std::memory_order_relaxed)>0.5f;
     stemSoloB[st]=sb&&sb->load(std::memory_order_relaxed)>0.5f;
    }

    const bool anySoloA=std::any_of(std::begin(stemSoloA),std::end(stemSoloA),[](bool v){return v;});
    const bool anySoloB=std::any_of(std::begin(stemSoloB),std::end(stemSoloB),[](bool v){return v;});
    for(int st=0;st<4;++st){
     stemLevelA[static_cast<size_t>(st)].setTargetValue((!stemMuteA[st]&&(!anySoloA||stemSoloA[st]))?stemGainA[st]:0.0f);
     stemLevelB[static_cast<size_t>(st)].setTargetValue((!stemMuteB[st]&&(!anySoloB||stemSoloB[st]))?stemGainB[st]:0.0f);
    }
    const auto loadCached=[](const RawParameter* value,float fallback) noexcept {
        return value!=nullptr?value->load(std::memory_order_relaxed):fallback;
    };
    gainA.setTargetValue(std::pow(loadCached(mixParams[0],0.85f),2.0f)*0.5f);
    gainB.setTargetValue(std::pow(loadCached(mixParams[1],0.85f),2.0f)*0.5f);
    panA.setTargetValue(loadCached(panParams[0],0.0f));
    panB.setTargetValue(loadCached(panParams[1],0.0f));
    const float colorControl=loadCached(colorParam,0.0f);
    colorA.setTargetValue(colorControl); colorB.setTargetValue(colorControl);

    const auto& dA=deckDParams[0]; const auto& dB=deckDParams[1];
    const bool dEnableA=loadCached(dA[0],0.0f)>0.5f;
    const bool dEnableB=loadCached(dB[0],0.0f)>0.5f;
    const bool dAutoA=loadCached(dA[1],1.0f)>0.5f;
    const bool dAutoB=loadCached(dB[1],1.0f)>0.5f;
    const float thA=loadCached(dA[2],-18.0f),raA=loadCached(dA[3],2.2f);
    const float loA=loadCached(dA[4],0.0f),miA=loadCached(dA[5],0.0f),hiA=loadCached(dA[6],0.0f);
    const float liA=loadCached(dA[7],-1.0f),trA=loadCached(dA[8],0.0f);
    const float thB=loadCached(dB[2],-18.0f),raB=loadCached(dB[3],2.2f);
    const float loB=loadCached(dB[4],0.0f),miB=loadCached(dB[5],0.0f),hiB=loadCached(dB[6],0.0f);
    const float liB=loadCached(dB[7],-1.0f),trB=loadCached(dB[8],0.0f);

    const double speedA=getPlaybackRatio(0), speedB=getPlaybackRatio(1);
    const bool scratchingA=scratchActiveA.load(std::memory_order_relaxed);
    const bool scratchingB=scratchActiveB.load(std::memory_order_relaxed);
    bool loopReadA=loopA.load(std::memory_order_relaxed);
    bool loopReadB=loopB.load(std::memory_order_relaxed);
    if(getDurationAlignmentMode()==m1::DurationAlignmentMode::RepeatShort &&
       trackA && trackB && trackA->rate>0.0 && trackB->rate>0.0 &&
       !scratchingA && !scratchingB){
     const double durationA=static_cast<double>(trackA->audio.getNumSamples())/trackA->rate/speedA;
     const double durationB=static_cast<double>(trackB->audio.getNumSamples())/trackB->rate/speedB;
     loopReadA=m1::shouldRepeatDeck(durationA,durationB,0);
     loopReadB=m1::shouldRepeatDeck(durationA,durationB,1);
     loopReadA=loopReadA||loopA.load(std::memory_order_relaxed);
     loopReadB=loopReadB||loopB.load(std::memory_order_relaxed);
    }
    const double playbackA=scratchingA?scratchVelocityA.load(std::memory_order_relaxed):speedA;
    const double playbackB=scratchingB?scratchVelocityB.load(std::memory_order_relaxed):speedB;
    shifterA.setSemitones(scratchingA?0.0f:juce::jlimit(-24.0f,24.0f,pitchShiftA.load()-static_cast<float>(12.0*std::log2(speedA))));
    shifterB.setSemitones(scratchingB?0.0f:juce::jlimit(-24.0f,24.0f,pitchShiftB.load()-static_cast<float>(12.0*std::log2(speedB))));
    // Snapshot the scratch heads once per block. The UI can move either head
    // while this block is rendering, so the audio thread must not later publish
    // a stale position over a newer mouse-drag update.
    const double scratchStartA=scratchingA?scratchPositionA.load(std::memory_order_relaxed):0.0;
    const double scratchStartB=scratchingB?scratchPositionB.load(std::memory_order_relaxed):0.0;
    const double sourceStartA=scratchingA?scratchStartA*(trackA?trackA->rate:48000.0):(transportTime*speedA+seekA.load())*(trackA?trackA->rate:48000.0);
    const double sourceStartB=scratchingB?scratchStartB*(trackB?trackB->rate:48000.0):(transportTime*speedB+seekB.load())*(trackB?trackB->rate:48000.0);
    const int totalSamples=out.getNumSamples();
    const int chunkCapacity=deckBufferA.getNumSamples();
    // Host blocks can exceed the prepareToPlay hint. Process bounded chunks:
    // no audio-thread allocation, no dropped tail, and no repeated final sample.
    for (int offset=0; offset<totalSamples; offset+=chunkCapacity) {
        const int chunk=juce::jmin(chunkCapacity,totalSamples-offset);
        deckBufferA.clear(0,chunk); deckBufferA.clear(1,chunk);
        deckBufferB.clear(0,chunk); deckBufferB.clear(1,chunk);
        for (int i=0;i<chunk;++i) {
            double sampleA=sourceStartA+static_cast<double>(offset+i)*playbackA*(trackA?trackA->rate/rate:1.0);
            double sampleB=sourceStartB+static_cast<double>(offset+i)*playbackB*(trackB?trackB->rate/rate:1.0);
            // With looping disabled, scratch holds at the source edge instead
            // of reading silence and wrapping around on the next audio block.
            if(scratchingA && !loopReadA && trackA)
                sampleA=m1::scratch::clampScratchSamplePosition(sampleA,trackA->audio.getNumSamples());
            if(scratchingB && !loopReadB && trackB)
                sampleB=m1::scratch::clampScratchSamplePosition(sampleB,trackB->audio.getNumSamples());
            if(stemSetA){
             float l=0.0f,r=0.0f;const double stemPosition=sampleA*(stemSetA->rate/(trackA?trackA->rate:stemSetA->rate));
             for(int st=0;st<4;++st){const float level=stemLevelA[static_cast<size_t>(st)].getNextValue();if(level>0.000001f){l+=readSample(stemSetA->audio[static_cast<size_t>(st)],0,stemPosition,loopReadA,scratchingA)*level;r+=readSample(stemSetA->audio[static_cast<size_t>(st)],1,stemPosition,loopReadA,scratchingA)*level;}}
             deckBufferA.setSample(0,i,l);deckBufferA.setSample(1,i,r);
            }else{
             deckBufferA.setSample(0,i,trackA?readSample(trackA->audio,0,sampleA,loopReadA,scratchingA):0.0f);
             deckBufferA.setSample(1,i,trackA?readSample(trackA->audio,trackA->audio.getNumChannels()>1?1:0,sampleA,loopReadA,scratchingA):0.0f);
            }
            if(stemSetB){
             float l=0.0f,r=0.0f;const double stemPosition=sampleB*(stemSetB->rate/(trackB?trackB->rate:stemSetB->rate));
             for(int st=0;st<4;++st){const float level=stemLevelB[static_cast<size_t>(st)].getNextValue();if(level>0.000001f){l+=readSample(stemSetB->audio[static_cast<size_t>(st)],0,stemPosition,loopReadB,scratchingB)*level;r+=readSample(stemSetB->audio[static_cast<size_t>(st)],1,stemPosition,loopReadB,scratchingB)*level;}}
             deckBufferB.setSample(0,i,l);deckBufferB.setSample(1,i,r);
            }else{
             deckBufferB.setSample(0,i,trackB?readSample(trackB->audio,0,sampleB,loopReadB,scratchingB):0.0f);
             deckBufferB.setSample(1,i,trackB?readSample(trackB->audio,trackB->audio.getNumChannels()>1?1:0,sampleB,loopReadB,scratchingB):0.0f);
            }
        }
        shifterA.process(deckBufferA, chunk);
        shifterB.process(deckBufferB, chunk);
        for (int i=0;i<chunk;++i) {
            const float ga=gainA.getNextValue()*transitionFadeA.getNextValue();
            const float gb=gainB.getNextValue()*transitionFadeB.getNextValue();
            const float pa=panA.getNextValue(), pb=panB.getNextValue();
            float aL=deckBufferA.getSample(0,i), aR=deckBufferA.getSample(1,i);
            float bL=deckBufferB.getSample(0,i), bR=deckBufferB.getSample(1,i);
            if(dEnableA) processD(dStateA,aL,aR,rate,thA,raA,loA,miA,hiA,liA,trA,dAutoA);
            if(dEnableB) processD(dStateB,bL,bR,rate,thB,raB,loB,miB,hiB,liB,trB,dAutoB);
            const float ca=colorA.getNextValue(), cb=colorB.getNextValue();
            const float driveA=1.0f+ca*2.8f, driveB=1.0f+cb*2.8f;
            const float normA=1.0f/driveA, normB=1.0f/driveB;
            if(ca>0.0001f){aL+=(std::tanh(aL*driveA)*normA-aL)*ca;aR+=(std::tanh(aR*driveA)*normA-aR)*ca;}
            if(cb>0.0001f){bL+=(std::tanh(bL*driveB)*normB-bL)*cb;bR+=(std::tanh(bR*driveB)*normB-bR)*cb;}
            const float al=std::cos((pa+1.0f)*juce::MathConstants<float>::pi*0.25f)*ga;
            const float ar=std::sin((pa+1.0f)*juce::MathConstants<float>::pi*0.25f)*ga;
            const float bl=std::cos((pb+1.0f)*juce::MathConstants<float>::pi*0.25f)*gb;
            const float br=std::sin((pb+1.0f)*juce::MathConstants<float>::pi*0.25f)*gb;
            float left=aL*al+bL*bl, right=aR*ar+bR*br;
            const float peak=juce::jmax(std::abs(left),std::abs(right));
            const float limiterCoeff=static_cast<float>(std::exp(-1.0/(rate*(peak>masterLimiterEnvelope?0.0015:0.120))));
            masterLimiterEnvelope=limiterCoeff*masterLimiterEnvelope+(1.0f-limiterCoeff)*peak;
            const float limiterLevel=juce::jmax(peak,masterLimiterEnvelope);
            const float masterGain=limiterLevel>0.98f?0.98f/limiterLevel:1.0f;
            left*=masterGain; right*=masterGain;
            const int outputSample=offset+i;
            if(out.getNumChannels()==1) out.setSample(0,outputSample,(left+right)*0.5f);
            else { out.setSample(0,outputSample,left); out.setSample(1,outputSample,right); }
        }
    }
    if(scratchingA && trackA){
        const double duration=static_cast<double>(trackA->audio.getNumSamples())/trackA->rate;
        const double next=m1::scratch::advanceScratchPosition(
            scratchStartA,playbackA,static_cast<double>(totalSamples)/rate,
            duration,trackA->rate,loopReadA);
        // Publish the rendered head only if the UI has not moved it since the
        // block snapshot. A failed compare/exchange deliberately preserves the
        // newer position supplied by the user's drag.
        double expected=scratchStartA;
        scratchPositionA.compare_exchange_strong(expected,next,std::memory_order_relaxed);
    }
    if(scratchingB && trackB){
        const double duration=static_cast<double>(trackB->audio.getNumSamples())/trackB->rate;
        const double next=m1::scratch::advanceScratchPosition(
            scratchStartB,playbackB,static_cast<double>(totalSamples)/rate,
            duration,trackB->rate,loopReadB);
        double expected=scratchStartB;
        scratchPositionB.compare_exchange_strong(expected,next,std::memory_order_relaxed);
    }
}

std::shared_ptr<const HuntericeRecordsM1AudioProcessor::Track> HuntericeRecordsM1AudioProcessor::getTrack(int i)const{if(i<0||i>1)return nullptr;return i==0?std::atomic_load(&a):std::atomic_load(&b);}
std::uint64_t HuntericeRecordsM1AudioProcessor::getTrackRevision(int i)const noexcept{
 return i<0||i>1?0:trackRevision[static_cast<size_t>(i)].load(std::memory_order_acquire);
}
void HuntericeRecordsM1AudioProcessor::clearTrack(int i){
 if(i<0||i>1)return;
 const int otherDeck=1-i;
 const double anchorTime=hostTime.load(std::memory_order_relaxed);
 const bool otherScratching=(otherDeck==0?scratchActiveA:scratchActiveB).load(std::memory_order_relaxed);
 const double otherPosition=otherScratching
  ?(otherDeck==0?scratchPositionA:scratchPositionB).load(std::memory_order_relaxed)
  :juce::jmax(0.0,anchorTime*getPlaybackRatio(otherDeck)
       +(otherDeck==0?seekA:seekB).load(std::memory_order_relaxed));
 trackRevision[static_cast<size_t>(i)].fetch_add(1,std::memory_order_acq_rel);
 auto old=i==0?std::atomic_exchange(&a,std::shared_ptr<Track>{})
              :std::atomic_exchange(&b,std::shared_ptr<Track>{});
 auto oldStems=i==0?std::atomic_exchange(&stemsA,std::shared_ptr<const StemSet>{})
                    :std::atomic_exchange(&stemsB,std::shared_ptr<const StemSet>{});
 if(old||oldStems){
  std::lock_guard<std::mutex> lock(retiredMutex);
  if(old)retired.push_back(std::move(old));
  if(oldStems)retiredStemSets.push_back(std::move(oldStems));
 }
 (i==0?bpmA:bpmB).store(120.0);
 (i==0?detectedBpmA:detectedBpmB).store(120.0);
 (i==0?seekA:seekB).store(0.0);
 (i==0?scratchActiveA:scratchActiveB).store(false,std::memory_order_release);
 (i==0?scratchVelocityA:scratchVelocityB).store(0.0);
 (i==0?deckRevisionA:deckRevisionB).fetch_add(1,std::memory_order_release);
 (i==0?keyA:keyB).store(-1);
 (i==0?pitchShiftA:pitchShiftB).store(0.0f);
 (otherDeck==0?seekA:seekB).store(
  m1::scratch::seekOffsetForPosition(otherPosition,anchorTime,getPlaybackRatio(otherDeck)),std::memory_order_relaxed);
}
std::shared_ptr<const HuntericeRecordsM1AudioProcessor::StemSet> HuntericeRecordsM1AudioProcessor::getStemSet(int i)const{return i==0?std::atomic_load(&stemsA):(i==1?std::atomic_load(&stemsB):nullptr);}
void HuntericeRecordsM1AudioProcessor::installStemSet(int i,std::shared_ptr<const StemSet> set){
 if(i<0||i>1)return;
 auto old=i==0?std::atomic_exchange(&stemsA,std::move(set)):std::atomic_exchange(&stemsB,std::move(set));
 if(old){std::lock_guard<std::mutex> lock(retiredMutex);retiredStemSets.push_back(std::move(old));}
}
void HuntericeRecordsM1AudioProcessor::loadStemSetAsync(int i,const juce::File& folder,std::function<void(bool,juce::String)> cb){
 if(i<0||i>1){if(cb)cb(false,"Invalid deck selection.");return;}
 const auto source=getTrack(i);
 if(!source){if(cb)cb(false,"Load audio into the selected deck before loading stems.");return;}
 imports.addJob(new M1StemImport(*this,i,folder,source,std::move(cb)),true);
}
void HuntericeRecordsM1AudioProcessor::loadTrackAsync(int i,const juce::File&f,std::function<void(bool,juce::String)>cb){
 if(i<0||i>1){if(cb)cb(false,"Invalid deck selection.");return;}
 const auto revision=trackRevision[static_cast<size_t>(i)].fetch_add(1,std::memory_order_acq_rel)+1;
 imports.addJob(new M1Import(*this,i,f,revision,std::move(cb)),true);
}
void HuntericeRecordsM1AudioProcessor::separateTrackAsync(
 int deck,const juce::File& modelDirectory,const juce::File& outputDirectory,
 std::function<void(bool,juce::String)> callback){
 if(deck<0||deck>1){
  if(callback)callback(false,"Invalid deck selection.");
  return;
 }
 duJobs.addJob(new M1DUJob(*this,deck,modelDirectory,outputDirectory,std::move(callback)),true);
}


void HuntericeRecordsM1AudioProcessor::exportProcessedStemsAsync(
 int deck,const juce::File& outputDirectory,std::function<void(bool,juce::String)> callback){
 if(deck<0||deck>1){if(callback)callback(false,"Invalid deck selection.");return;}
 imports.addJob(new M1StemExportJob(*this,deck,outputDirectory,std::move(callback)),true);
}

void HuntericeRecordsM1AudioProcessor::cancelSeparation() noexcept {
 // Request cooperative cancellation; the worker terminates the Python/Demucs
 // process tree and removes its private temporary files before completing.
 duJobs.removeAllJobs(true,0);
}
bool HuntericeRecordsM1AudioProcessor::loadTrack(int i,const juce::File&f,juce::String&e,
 const std::function<bool()>& shouldCancel){
 if(shouldCancel&&shouldCancel()){e="Import cancelled.";return false;}
 if(i<0||i>1||!f.existsAsFile()){e="File not found";return false;}
 juce::AudioFormatManager fm;fm.registerBasicFormats();std::unique_ptr<juce::AudioFormatReader>rd(fm.createReaderFor(f));
 if(!rd||rd->sampleRate<8000||rd->sampleRate>96000||rd->lengthInSamples<1){e="Unsupported audio or sample rate (8–96 kHz supported)";return false;}
 if(rd->lengthInSamples>std::numeric_limits<int>::max()){e="Audio file is too long for the current playback buffer.";return false;}
 const int n=static_cast<int>(rd->lengthInSamples);
 const auto requiredBytes=static_cast<std::uint64_t>(n)*2ull*sizeof(float);
 constexpr std::uint64_t maxTrackBytes=512ull*1024ull*1024ull;
 if(requiredBytes>maxTrackBytes){e="Audio file exceeds the 512 MiB in-memory track limit.";return false;}
 auto tr=std::make_shared<Track>();tr->audio.setSize(2,n);tr->audio.clear();tr->rate=rd->sampleRate;tr->path=f.getFullPathName();
 const bool stereo=rd->numChannels>1;
 if(!rd->read(&tr->audio,0,n,0,true,stereo)){e="Audio decode failed";return false;}
 if(shouldCancel&&shouldCancel()){e="Import cancelled.";return false;}
 if(!stereo)tr->audio.copyFrom(1,0,tr->audio,0,0,n);
 tr->peaks.resize(640);
 for(size_t p=0;p<tr->peaks.size();++p){
  if((p&15u)==0u&&shouldCancel&&shouldCancel()){e="Import cancelled.";return false;}
  const auto sampleCount=static_cast<size_t>(n);
  const int s=static_cast<int>(p*sampleCount/tr->peaks.size());
  const int z=juce::jmax(s+1,static_cast<int>((p+1)*sampleCount/tr->peaks.size()));
  float v=0.0f;
  for(int c=0;c<2;++c)for(int j=s;j<juce::jmin(z,n);++j)v=juce::jmax(v,std::abs(tr->audio.getSample(c,j)));
  tr->peaks[p]=v;
 }
 if(shouldCancel&&shouldCancel()){e="Import cancelled.";return false;}
 const auto bpmResult=m1::detectBpm(tr->audio,tr->rate);
 if(shouldCancel&&shouldCancel()){e="Import cancelled.";return false;}
 const int otherDeck=1-i;
 const double anchorTime=hostTime.load(std::memory_order_relaxed);
 const bool otherScratching=(otherDeck==0?scratchActiveA:scratchActiveB).load(std::memory_order_relaxed);
 const double otherPosition=otherScratching
  ?(otherDeck==0?scratchPositionA:scratchPositionB).load(std::memory_order_relaxed)
  :juce::jmax(0.0,anchorTime*getPlaybackRatio(otherDeck)
       +(otherDeck==0?seekA:seekB).load(std::memory_order_relaxed));
 auto old=i==0?std::atomic_exchange(&a,tr):std::atomic_exchange(&b,tr);
 auto oldStems=i==0?std::atomic_exchange(&stemsA,std::shared_ptr<const StemSet>{})
                   :std::atomic_exchange(&stemsB,std::shared_ptr<const StemSet>{});
 if(old||oldStems){std::lock_guard<std::mutex>l(retiredMutex);
  if(old)retired.push_back(std::move(old));
  if(oldStems)retiredStemSets.push_back(std::move(oldStems));
 }
 const double detected=bpmResult.valid()?bpmResult.bpm:120.0;
 (i==0?detectedBpmA:detectedBpmB).store(detected);
 if(!getTrack(otherDeck)){bpmA.store(detected);bpmB.store(detected);}
 (i==0?bpmOffsetA:bpmOffsetB).store(0.0);
 (i==0?seekA:seekB).store(0.0);
 (otherDeck==0?seekA:seekB).store(
  m1::scratch::seekOffsetForPosition(otherPosition,anchorTime,getPlaybackRatio(otherDeck)),std::memory_order_relaxed);
 e.clear();return true;
}
void HuntericeRecordsM1AudioProcessor::matchKeyAsync(int deck,std::function<void(bool,juce::String)> cb){
 if(deck<0||deck>1){if(cb)cb(false,"Invalid deck.");return;}
 imports.addJob(new M1KeyMatch(*this,deck,std::move(cb)),true);
}
void HuntericeRecordsM1AudioProcessor::applyMatchKey(int deck,const m1::KeyResult& ka,const m1::KeyResult& kb){
 if(deck<0||deck>1)return;
 keyA.store(ka.tonic,std::memory_order_release);keyB.store(kb.tonic,std::memory_order_release);
 minorA.store(ka.minor,std::memory_order_release);minorB.store(kb.minor,std::memory_order_release);
 const auto& from=deck==0?ka:kb;const auto& to=deck==0?kb:ka;
 const int shift=m1::findBestMatchShift(from,to);
 // Match Key is a one-deck correction: transpose the selected source deck
 // and explicitly clear any previous correction on the opposite deck.
 // Bump the selected deck revision so its DSP history is reset safely on
 // the audio thread before the new pitch target is rendered.
 pitchShiftA.store(deck==0?static_cast<float>(shift):0.0f,std::memory_order_release);
 pitchShiftB.store(deck==1?static_cast<float>(shift):0.0f,std::memory_order_release);
 (deck==0?deckRevisionA:deckRevisionB).fetch_add(1,std::memory_order_release);
}
juce::String HuntericeRecordsM1AudioProcessor::getDetectedKey(int deck)const{
 const int k=(deck==0?keyA:keyB).load();if(k<0)return "Not analysed";
 static const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
 return juce::String(names[k])+((deck==0?minorA:minorB).load()?" minor":" major");
}
float HuntericeRecordsM1AudioProcessor::getPitchShift(int deck)const{return deck<0||deck>1?0.0f:(deck==0?pitchShiftA:pitchShiftB).load();}

void HuntericeRecordsM1AudioProcessor::adjustBpm(int i,double d){if(i<0||i>1||!std::isfinite(d))return;setBpm(i,getBpm(i)+d);}
void HuntericeRecordsM1AudioProcessor::setBpm(int i,double v){
 if(i<0||i>1||!std::isfinite(v))return;
 const double anchorTime=hostTime.load(std::memory_order_relaxed);
 const auto currentPosition=[&](int deck){
  const bool scratching=(deck==0?scratchActiveA:scratchActiveB).load(std::memory_order_relaxed);
  if(scratching)return (deck==0?scratchPositionA:scratchPositionB).load(std::memory_order_relaxed);
  return juce::jmax(0.0,anchorTime*getPlaybackRatio(deck)
       +(deck==0?seekA:seekB).load(std::memory_order_relaxed));
 };
 const double positionA=currentPosition(0),positionB=currentPosition(1);
 const double target=juce::jlimit(20.0,400.0,v);
 bpmA.store(target,std::memory_order_relaxed);
 bpmB.store(target,std::memory_order_relaxed);
 seekA.store(m1::scratch::seekOffsetForPosition(positionA,anchorTime,getPlaybackRatio(0)),std::memory_order_relaxed);
 seekB.store(m1::scratch::seekOffsetForPosition(positionB,anchorTime,getPlaybackRatio(1)),std::memory_order_relaxed);
}
double HuntericeRecordsM1AudioProcessor::getBpm(int i)const{
 if(i<0||i>1)return 120.0;
 return (i==0?bpmA:bpmB).load(std::memory_order_relaxed);
}
double HuntericeRecordsM1AudioProcessor::getDetectedBpm(int i)const{return i<0||i>1?120.0:(i==0?detectedBpmA:detectedBpmB).load();}
bool HuntericeRecordsM1AudioProcessor::isHostBpmAvailable()const noexcept{return hostBpmAvailable.load(std::memory_order_acquire);}
double HuntericeRecordsM1AudioProcessor::getPlaybackRatio(int i)const noexcept{
 if(i<0||i>1)return 1.0;
 const double base=m1::alignedPlaybackRatio(i,0.0,getBpm(0),getDetectedBpm(0),
                                             0.0,getBpm(0),getDetectedBpm(1));
 if(getDurationAlignmentMode()!=m1::DurationAlignmentMode::PitchPreservingStretch)return base;
 const auto trackA=std::atomic_load(&a), trackB=std::atomic_load(&b);
 if(!trackA||!trackB||trackA->rate<=0.0||trackB->rate<=0.0)return base;
 const double ratioA=m1::alignedPlaybackRatio(0,0.0,getBpm(0),getDetectedBpm(0),0.0,getBpm(0),getDetectedBpm(1));
 const double ratioB=m1::alignedPlaybackRatio(1,0.0,getBpm(0),getDetectedBpm(0),0.0,getBpm(0),getDetectedBpm(1));
 const double durationA=static_cast<double>(trackA->audio.getNumSamples())/trackA->rate/ratioA;
 const double durationB=static_cast<double>(trackB->audio.getNumSamples())/trackB->rate/ratioB;
 const double shorter=juce::jmin(durationA,durationB), longer=juce::jmax(durationA,durationB);
 if(shorter<=0.0||longer<=0.0||durationA==durationB)return base;
 return m1::durationAlignedPlaybackRatio(
     base,durationA,durationB,i,m1::DurationAlignmentMode::PitchPreservingStretch);
}
void HuntericeRecordsM1AudioProcessor::setLoopEnabled(int i,bool enabled) noexcept{if(i==0)loopA.store(enabled,std::memory_order_release);else if(i==1)loopB.store(enabled,std::memory_order_release);}
bool HuntericeRecordsM1AudioProcessor::isLoopEnabled(int i)const noexcept{return i==0?loopA.load(std::memory_order_acquire):(i==1?loopB.load(std::memory_order_acquire):false);}
void HuntericeRecordsM1AudioProcessor::seek(int i,double s){
 if(i<0||i>1||!std::isfinite(s))return;
 const double ratio=getPlaybackRatio(i);
 const double anchorTime=hostTime.load(std::memory_order_relaxed);
 (i==0?seekA:seekB).store(m1::scratch::seekOffsetForPosition(s,anchorTime,ratio),std::memory_order_relaxed);
 (i==0?deckRevisionA:deckRevisionB).fetch_add(1,std::memory_order_release);
}
double HuntericeRecordsM1AudioProcessor::position(int i)const{
 if(i<0||i>1)return 0.0;
 auto t=getTrack(i);if(!t||t->audio.getNumSamples()==0)return 0;
 const double d=t->audio.getNumSamples()/t->rate;
 if((i==0?scratchActiveA:scratchActiveB).load(std::memory_order_relaxed))
  return juce::jlimit(0.0,d,(i==0?scratchPositionA:scratchPositionB).load(std::memory_order_relaxed));
 const double raw=juce::jmax(0.0,hostTime.load()*getPlaybackRatio(i)+(i==0?seekA:seekB).load());
 bool autoRepeat=false;
 if(getDurationAlignmentMode()==m1::DurationAlignmentMode::RepeatShort){
  const auto aTrack=std::atomic_load(&a),bTrack=std::atomic_load(&b);
  if(aTrack&&bTrack&&aTrack->rate>0.0&&bTrack->rate>0.0){
   const double durationA=static_cast<double>(aTrack->audio.getNumSamples())/aTrack->rate/getPlaybackRatio(0);
   const double durationB=static_cast<double>(bTrack->audio.getNumSamples())/bTrack->rate/getPlaybackRatio(1);
   autoRepeat=m1::shouldRepeatDeck(durationA,durationB,i);
  }
 }
 return (isLoopEnabled(i)||autoRepeat)?std::fmod(raw,d):juce::jlimit(0.0,d,raw);
}
void HuntericeRecordsM1AudioProcessor::beginScratch(int i,double seconds){
 if(i<0||i>1)return;
 auto t=getTrack(i);if(!t||t->rate<=0.0)return;
 const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
 const double pos=m1::scratch::clampScratchPosition(seconds,duration,t->rate);
 (i==0?scratchPositionA:scratchPositionB).store(pos,std::memory_order_relaxed);
 (i==0?scratchVelocityA:scratchVelocityB).store(0.0,std::memory_order_relaxed);
 (i==0?scratchActiveA:scratchActiveB).store(true,std::memory_order_release);
 (i==0?deckRevisionA:deckRevisionB).fetch_add(1,std::memory_order_release);
}
void HuntericeRecordsM1AudioProcessor::updateScratch(int i,double seconds,double velocity){
 if(i<0||i>1)return;
 auto t=getTrack(i);if(!t||t->rate<=0.0)return;
 const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
 const double pos=m1::scratch::clampScratchPosition(seconds,duration,t->rate);
 const float amount=parameters.getRawParameterValue("scratch")->load();
 const double sensitivity=0.25+2.75*static_cast<double>(amount);
 (i==0?scratchPositionA:scratchPositionB).store(pos,std::memory_order_relaxed);
 (i==0?scratchVelocityA:scratchVelocityB).store(m1::scratch::sanitizeScratchVelocity(velocity,sensitivity),std::memory_order_relaxed);
}
void HuntericeRecordsM1AudioProcessor::endScratch(int i){
 if(i<0||i>1)return;
 auto& active=i==0?scratchActiveA:scratchActiveB;
 if(!active.load(std::memory_order_acquire))return;
 const double pos=(i==0?scratchPositionA:scratchPositionB).load(std::memory_order_relaxed);
 const double anchorTime=hostTime.load(std::memory_order_relaxed);
 (i==0?seekA:seekB).store(m1::scratch::seekOffsetForPosition(pos,anchorTime,getPlaybackRatio(i)),std::memory_order_relaxed);
 (i==0?scratchVelocityA:scratchVelocityB).store(0.0,std::memory_order_relaxed);
 active.store(false,std::memory_order_release);
 (i==0?deckRevisionA:deckRevisionB).fetch_add(1,std::memory_order_release);
}
void HuntericeRecordsM1AudioProcessor::setEditorSize(int width,int height) noexcept {
 editorWidth.store(juce::jlimit(688,2064,width),std::memory_order_relaxed);
 editorHeight.store(juce::jlimit(384,1152,height),std::memory_order_relaxed);
}
juce::Point<int> HuntericeRecordsM1AudioProcessor::getEditorSize() const noexcept {
 const int w=juce::jlimit(688,2064,editorWidth.load(std::memory_order_relaxed));
 const int h=juce::jlimit(384,1152,editorHeight.load(std::memory_order_relaxed));
 return {w,h};
}
void HuntericeRecordsM1AudioProcessor::collectRetired(){
 std::lock_guard<std::mutex>l(retiredMutex);
 retired.erase(std::remove_if(retired.begin(),retired.end(),[](auto&p){return p.use_count()==1;}),retired.end());
 retiredStemSets.erase(std::remove_if(retiredStemSets.begin(),retiredStemSets.end(),[](auto&p){return p.use_count()==1;}),retiredStemSets.end());
}
void HuntericeRecordsM1AudioProcessor::getStateInformation(juce::MemoryBlock&d){
 auto s=parameters.copyState();auto x=getTrack(0),y=getTrack(1);
 s.setProperty("aPath",x?x->path:juce::String(),nullptr);s.setProperty("bPath",y?y->path:juce::String(),nullptr);
 auto sa=getStemSet(0),sb=getStemSet(1);
 s.setProperty("aStemPath",sa?sa->directory:juce::String(),nullptr);s.setProperty("bStemPath",sb?sb->directory:juce::String(),nullptr);
 s.setProperty("aBpm",getBpm(0),nullptr);s.setProperty("bBpm",getBpm(1),nullptr);
 s.setProperty("durationAlignmentMode",durationAlignmentMode.load(std::memory_order_relaxed),nullptr);
 s.setProperty("aLoop",loopA.load(),nullptr);s.setProperty("bLoop",loopB.load(),nullptr);
 s.setProperty("editorWidth",editorWidth.load(),nullptr);s.setProperty("editorHeight",editorHeight.load(),nullptr);
 if(auto xml=s.createXml())copyXmlToBinary(*xml,d);
}
void HuntericeRecordsM1AudioProcessor::restorePath(int i,juce::String p,double targetBpm,juce::String stemPath){
 if(p.isNotEmpty()){
  const auto gate=callbackGate;
  loadTrackAsync(i,juce::File(p),[gate,i,p,targetBpm,stemPath](bool ok,juce::String){
   if(!ok||!gate)return;
   // A worker may post this callback just before processor teardown. The
   // shared gate serialises callback access with destructor invalidation.
   std::lock_guard<std::mutex> lock(gate->mutex);
   auto* processor=gate->owner;
   if(!processor)return;
   // State restoration is asynchronous. A user may load a different track
   // before this callback is dispatched; never apply the saved BPM or stems
   // to that replacement deck.
   const auto restoredTrack=processor->getTrack(i);
   if(!restoredTrack||restoredTrack->path!=p)return;
   if(targetBpm>=60.0)processor->setBpm(i,targetBpm);
   if(stemPath.isNotEmpty())processor->loadStemSetAsync(i,juce::File(stemPath),{});
  });
 }
}
void HuntericeRecordsM1AudioProcessor::setStateInformation(const void*d,int n){
 std::unique_ptr<juce::XmlElement>x(getXmlFromBinary(d,n));if(!x)return;
 auto s=juce::ValueTree::fromXml(*x);if(!s.isValid()||!s.hasType("M1_STATE"))return;
 auto ap=s.getProperty("aPath").toString(),bp=s.getProperty("bPath").toString();
 auto asp=s.getProperty("aStemPath").toString(),bsp=s.getProperty("bStemPath").toString();
 const double av=s.getProperty("aBpm",120.0),bv=s.getProperty("bBpm",120.0);
 // M-1 now has one shared target BPM. Older sessions may contain different
 // per-deck values, so restore Deck A's saved target as the common value
 // (falling back to Deck B only if A's value is invalid).
 const double commonBpm=std::isfinite(av)?juce::jlimit(20.0,400.0,av)
     :(std::isfinite(bv)?juce::jlimit(20.0,400.0,bv):120.0);
 const int savedDurationMode=juce::jlimit(0,1,static_cast<int>(s.getProperty("durationAlignmentMode",0)));
 const bool al=s.getProperty("aLoop",false),bl=s.getProperty("bLoop",false);
 setEditorSize(static_cast<int>(s.getProperty("editorWidth",1032)),static_cast<int>(s.getProperty("editorHeight",576)));
 for(auto*k:{"aPath","bPath","aStemPath","bStemPath","aBpm","bBpm","durationAlignmentMode","aLoop","bLoop","editorWidth","editorHeight"})s.removeProperty(k,nullptr);
 parameters.replaceState(s);bpmA.store(commonBpm);bpmB.store(commonBpm);durationAlignmentMode.store(savedDurationMode,std::memory_order_relaxed);loopA.store(al);loopB.store(bl);bpmOffsetA.store(0.0);bpmOffsetB.store(0.0);
 restorePath(0,ap,commonBpm,asp);restorePath(1,bp,commonBpm,bsp);
}
juce::AudioProcessorEditor* HuntericeRecordsM1AudioProcessor::createEditor(){return new HuntericeRecordsM1AudioProcessorEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new HuntericeRecordsM1AudioProcessor();}

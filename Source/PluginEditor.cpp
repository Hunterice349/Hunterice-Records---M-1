#include "PluginEditor.h"

namespace {
juce::Image image(const char*p,int n){return juce::ImageCache::getFromMemory(p,size_t(n));}
void style(juce::Button&b){
 b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff111316));
 b.setColour(juce::TextButton::textColourOffId,juce::Colours::white);
 b.setColour(juce::TextButton::textColourOnId,juce::Colour(0xff75dcff));
}
constexpr float W=1376,H=768;
}

HuntericeRecordsM1AudioProcessorEditor::HuntericeRecordsM1AudioProcessorEditor(HuntericeRecordsM1AudioProcessor&p)
 :AudioProcessorEditor(&p),proc(p),
  chassis(image(M1Assets::Case_jpg,M1Assets::Case_jpgSize)),
  duArt(image(M1Assets::ButtonDU_png,M1Assets::ButtonDU_pngSize)),
  color(image(M1Assets::KnobColor_png,M1Assets::KnobColor_pngSize)),
  scratch(image(M1Assets::KnobScratch_png,M1Assets::KnobScratch_pngSize)),
  mixA(image(M1Assets::KnobMixA_png,M1Assets::KnobMixA_pngSize)),
  panA(image(M1Assets::KnobPanA_png,M1Assets::KnobPanA_pngSize)),
  mixB(image(M1Assets::KnobMixB_png,M1Assets::KnobMixB_pngSize)),
  panB(image(M1Assets::KnobPanB_png,M1Assets::KnobPanB_pngSize)),
  waveA(p,0),waveB(p,1){
 const auto appData=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
     .getChildFile("Hunterice Records").getChildFile("M-1");
 duModelDirectory=appData.getChildFile("models");
 duOutputDirectory=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
     .getChildFile("Hunterice Records").getChildFile("M-1 Stems");
 const auto savedSize=proc.getEditorSize();
 setSize(savedSize.x,savedSize.y);setResizable(true,true);setResizeLimits(688,384,2064,1152);getConstrainer()->setFixedAspectRatio(W/H);
 panA.setRange(-1,1,.001);panB.setRange(-1,1,.001);
 for(auto*c:std::array<juce::Component*,8>{&color,&scratch,&mixA,&panA,&mixB,&panB,&waveA,&waveB})addAndMakeVisible(c);
 for(auto*b:std::array<juce::TextButton*,8>{&dButtonA,&dButtonB,&downA,&upA,&downB,&upB,&mkA,&mkB}){
  style(*b);b->setLookAndFeel(&buttonLookAndFeel);addAndMakeVisible(b);
 }
 dClose.setLookAndFeel(&buttonLookAndFeel);
 dButtonA.setTooltip("Open Deck A processing rack");dButtonB.setTooltip("Open Deck B processing rack");
 du.setImages(false,true,true,duArt,1,juce::Colours::transparentBlack,duArt,.9f,juce::Colours::transparentBlack,duArt,.8f,juce::Colours::transparentBlack);addAndMakeVisible(du);
 for(auto*l:std::array<juce::Label*,3>{&bpmA,&bpmB,&status}){
  l->setJustificationType(juce::Justification::centred);l->setColour(juce::Label::textColourId,juce::Colours::white);addAndMakeVisible(l);
 }
 for(int deck=0;deck<2;++deck){
  auto*screen=deck==0?&bpmA:&bpmB;
  screen->setEditable(true,false,false);
  screen->setTooltip("Detected tempo is analysed on import. Click to set target BPM (60–200); arrows adjust by 0.1 BPM.");
  screen->onEditorHide=[this,deck,screen]{
   auto t=screen->getText().trim().replace(",",".");
   if(t.isNotEmpty() && t.containsOnly("0123456789+-."))
    proc.setBpm(deck,t.getDoubleValue());
   screen->setText(juce::String(proc.getBpm(deck),1),juce::dontSendNotification);
  };
 }
 bpmA.setColour(juce::Label::textColourId,juce::Colour(0xff65d9ff));bpmB.setColour(juce::Label::textColourId,juce::Colour(0xff65d9ff));
 const char*ids[]={"color","scratch","mixA","panA","mixB","panB"};
 juce::Slider*sl[]={&color,&scratch,&mixA,&panA,&mixB,&panB};
 for(int i=0;i<6;++i)attach[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters,ids[i],*sl[i]);

 dPanel.setVisible(false);addAndMakeVisible(dPanel);dPanel.setAlwaysOnTop(true);
 dTitle.setText("DECK PROCESSING",juce::dontSendNotification);
 dTitle.setColour(juce::Label::textColourId,juce::Colour(0xffe9f4fb));
 dTitle.setFont(juce::Font(19.0f,juce::Font::bold));dPanel.addAndMakeVisible(dTitle);
 style(dClose);dPanel.addAndMakeVisible(dClose);dClose.onClick=[this]{hideDPanel();};
 dEnableToggle.setColour(juce::ToggleButton::textColourId,juce::Colours::white);
 dAutoToggle.setColour(juce::ToggleButton::textColourId,juce::Colours::white);
 dPanel.addAndMakeVisible(dEnableToggle);dPanel.addAndMakeVisible(dAutoToggle);
 const std::array<juce::String,7>names={"COMP THRESHOLD","COMP RATIO","EQ LOW","EQ MID","EQ HIGH","LIMITER CEILING","TRANSIENT"};
 for(size_t i=0;i<dSliders.size();++i){
  dLabels[i].setText(names[i],juce::dontSendNotification);
  dLabels[i].setColour(juce::Label::textColourId,juce::Colour(0xffb7c8d4));
  dLabels[i].setFont(juce::Font(11.0f,juce::Font::bold));
  dPanel.addAndMakeVisible(dLabels[i]);
  dSliders[i].setSliderStyle(juce::Slider::LinearHorizontal);
  dSliders[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,64,22);
  dSliders[i].setColour(juce::Slider::trackColourId,juce::Colour(0xff58b9db));
  dSliders[i].setColour(juce::Slider::thumbColourId,juce::Colour(0xffe7f7ff));
  dSliders[i].setColour(juce::Slider::textBoxTextColourId,juce::Colours::white);
  dSliders[i].setColour(juce::Slider::textBoxBackgroundColourId,juce::Colour(0xff151b22));
  dSliders[i].setColour(juce::Slider::textBoxOutlineColourId,juce::Colour(0xff354956));
  dPanel.addAndMakeVisible(dSliders[i]);
 }
 dButtonA.onClick=[this]{showDPanel(0);};dButtonB.onClick=[this]{showDPanel(1);};
 waveA.setOnEmptyClick([this]{choose(0);});waveB.setOnEmptyClick([this]{choose(1);});
 waveA.setOnFileDrop([this](const juce::File&f){loadDroppedFile(0,f);});
 waveB.setOnFileDrop([this](const juce::File&f){loadDroppedFile(1,f);});
 downA.onClick=[this]{proc.adjustBpm(0,-.1);};upA.onClick=[this]{proc.adjustBpm(0,.1);};
 downB.onClick=[this]{proc.adjustBpm(1,-.1);};upB.onClick=[this]{proc.adjustBpm(1,.1);};
 mkA.setTooltip("Analyse both decks and match Deck A pitch to Deck B key");
 mkB.setTooltip("Analyse both decks and match Deck B pitch to Deck A key");
 mkA.onClick=[this]{
  juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
  statusText("MATCH KEY - analysing both tracks...");
  proc.matchKeyAsync(0,[safe](bool ok,juce::String message){if(safe)safe->statusText(ok?message:"MATCH KEY FAILED - "+message);});
 };
 mkB.onClick=[this]{
  juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
  statusText("MATCH KEY - analysing both tracks...");
  proc.matchKeyAsync(1,[safe](bool ok,juce::String message){if(safe)safe->statusText(ok?message:"MATCH KEY FAILED - "+message);});
 };
 du.setTooltip("Offline DU: separate the selected deck into drums, bass, other and vocals");
 du.onClick=[this]{showDUMenu();};
 statusText("M-1 READY — click a deck screen to load audio.");startTimerHz(24);
}

void HuntericeRecordsM1AudioProcessorEditor::M1ButtonLookAndFeel::drawButtonBackground(
 juce::Graphics&g,juce::Button&button,const juce::Colour&,bool hovered,bool down){
 const float width=static_cast<float>(button.getWidth()),height=static_cast<float>(button.getHeight());
 auto face=juce::Rectangle<float>(2.0f,2.0f,width-4.0f,height-5.0f);
 const float pressOffset=down?2.0f:0.0f;
 g.setColour(juce::Colour(0xa9000000));g.fillRoundedRectangle(face.translated(0.0f,3.0f),7.0f);
 auto raised=face.translated(0.0f,pressOffset);
 juce::ColourGradient gradient(down?juce::Colour(0xff101820):juce::Colour(0xff293944),0.0f,0.0f,
                               down?juce::Colour(0xff0a1117):juce::Colour(0xff18252d),0.0f,height,false);
 g.setGradientFill(gradient);g.fillRoundedRectangle(raised,7.0f);
 g.setColour(hovered?juce::Colour(0xff79dfff):juce::Colour(0xff536c79));
 g.drawRoundedRectangle(raised.reduced(0.5f),7.0f,down?1.5f:1.0f);
}
void HuntericeRecordsM1AudioProcessorEditor::Dial::paint(juce::Graphics& g){
 if(!image.isValid()||getWidth()<=0||getHeight()<=0)return;

 // The supplied artwork is a perspective-rendered 3D knob. Keep its body
 // completely stationary: rotating the bitmap rotates its perspective,
 // shadows and highlights, which makes the control look skewed and off-centre.
 const auto bounds=juce::Rectangle<float>(0.0f,0.0f,
     static_cast<float>(getWidth()),static_cast<float>(getHeight()));
 const float imageAspect=static_cast<float>(image.getWidth())
     /static_cast<float>(image.getHeight());
 const float imageWidth=juce::jmin(bounds.getWidth(),bounds.getHeight()*imageAspect);
 const float imageHeight=imageWidth/imageAspect;
 const juce::Rectangle<float> imageBounds(
     bounds.getCentreX()-imageWidth*0.5f,bounds.getCentreY()-imageHeight*0.5f,
     imageWidth,imageHeight);
 g.drawImageWithin(image,imageBounds.getX(),imageBounds.getY(),
                   imageBounds.getWidth(),imageBounds.getHeight(),
                   juce::RectanglePlacement::centred);

 // Only the small position marker moves. Its centre is derived from the
 // exact image bounds, so resizing cannot introduce a separate hit-area offset.
 const float v=juce::jlimit(0.0f,1.0f,static_cast<float>(
     (getValue()-getMinimum())/juce::jmax(0.0001,getMaximum()-getMinimum())));
 const float angle=juce::jmap(v,-2.35619449f,2.35619449f);
 const juce::Point<float> centre=imageBounds.getCentre();
 const float radius=juce::jmin(imageBounds.getWidth(),imageBounds.getHeight())*0.285f;
 const juce::Point<float> tip(centre.x+std::sin(angle)*radius,
                              centre.y-std::cos(angle)*radius);
 g.setColour(juce::Colour(0xd0000000));
 g.drawLine(centre.x+1.0f,centre.y+1.0f,tip.x+1.0f,tip.y+1.0f,4.0f);
 g.setColour(juce::Colour(0xff9beaff));
 g.drawLine(centre.x,centre.y,tip.x,tip.y,2.0f);
 g.setColour(juce::Colour(0xfff5fcff));
 g.fillEllipse(tip.x-2.0f,tip.y-2.0f,4.0f,4.0f);
}

void HuntericeRecordsM1AudioProcessorEditor::Dial::mouseDoubleClick(const juce::MouseEvent&){
 valueEditor.setText(juce::String(getValue(),3),juce::dontSendNotification);
 valueEditor.setBounds(getLocalBounds().withSizeKeepingCentre(76,24));
 valueEditor.setVisible(true);valueEditor.toFront(true);valueEditor.showEditor();
}

void HuntericeRecordsM1AudioProcessorEditor::Wave::paint(juce::Graphics&g){
 auto r=getLocalBounds().toFloat();
 g.setColour(juce::Colour(0xff03060b).withAlpha(.3f));g.fillRect(r);
 auto t=proc.getTrack(index);
 if(!t||t->peaks.empty()){
  g.setColour(juce::Colours::silver);
  g.drawFittedText(index==0?"LOAD TRACK A":"LOAD TRACK B",getLocalBounds(),juce::Justification::centred,1);
 }else{
  float h=index==0?.57f:.78f;
  h=std::fmod(h+proc.parameters.getRawParameterValue("color")->load()*.4f,1.0f);
  g.setColour(juce::Colour::fromHSV(h,.9f,1,1));
  const float cy=r.getCentreY(),hh=r.getHeight()*.43f;juce::Path p;
  for(size_t i=0;i<t->peaks.size();++i){
   const float x=r.getX()+r.getWidth()*static_cast<float>(i)/static_cast<float>(juce::jmax<size_t>(1,t->peaks.size()-1));
   const float y=t->peaks[i]*hh;
   p.startNewSubPath(x,cy-y);p.lineTo(x,cy+y);
  }
  g.strokePath(p,juce::PathStrokeType(1.2f));
  const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
  if(duration>0.0){
   const float fraction=static_cast<float>(juce::jlimit(0.0,1.0,proc.position(index)/duration));
   const float x=r.getX()+fraction*r.getWidth();
   g.setColour(juce::Colour(0xff58dfff).withAlpha(.22f));
   g.fillRect(x-3.0f,r.getY()+2.0f,6.0f,r.getHeight()-4.0f);
   g.setColour(juce::Colour(0xffb9f4ff));
   g.drawVerticalLine(juce::roundToInt(x),r.getY()+1.0f,r.getBottom()-1.0f);
   juce::Path marker;marker.startNewSubPath(x-5.0f,r.getY()+1.0f);
   marker.lineTo(x+5.0f,r.getY()+1.0f);marker.lineTo(x,r.getY()+9.0f);marker.closeSubPath();
   g.fillPath(marker);
  }
 }
 if(dragHover){
  g.setColour(juce::Colour(0xff62d9ff).withAlpha(.16f));g.fillRoundedRectangle(r.reduced(2.0f),7.0f);
  g.setColour(juce::Colour(0xff8be7ff));g.drawRoundedRectangle(r.reduced(2.0f),7.0f,2.0f);
  g.drawFittedText("DROP AUDIO TO LOAD",getLocalBounds(),juce::Justification::centred,1);
 }
}
void HuntericeRecordsM1AudioProcessorEditor::Wave::mouseDown(const juce::MouseEvent&e){
 auto t=proc.getTrack(index);
 if(!t){if(onEmptyClick)onEmptyClick();return;}
 if(!e.mods.isLeftButtonDown()||getWidth()<=0)return;
 const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
 const double target=juce::jlimit(0.0,duration,e.position.x/getWidth()*duration);
 const double playhead=proc.position(index);
 const float playheadX=static_cast<float>(playhead/duration)*getWidth();
 if(std::abs(e.position.x-playheadX)<=14.0f){
  scrubbing=true;lastScrubSeconds=playhead;lastScrubTimeMs=juce::Time::getMillisecondCounterHiRes();
  proc.beginScratch(index,playhead);
 }else{
  proc.seek(index,target);
 }
 repaint();
}
void HuntericeRecordsM1AudioProcessorEditor::Wave::mouseDrag(const juce::MouseEvent&e){
 if(!scrubbing)return;
 auto t=proc.getTrack(index);if(!t||getWidth()<=0)return;
 const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
 const double target=juce::jlimit(0.0,juce::jmax(0.0,duration-1.0/t->rate),e.position.x/getWidth()*duration);
 const double now=juce::Time::getMillisecondCounterHiRes();
 const double dt=juce::jmax(0.001,(now-lastScrubTimeMs)*0.001);
 const double velocity=(target-lastScrubSeconds)/dt;
 proc.updateScratch(index,target,velocity);
 lastScrubSeconds=target;lastScrubTimeMs=now;repaint();
}
void HuntericeRecordsM1AudioProcessorEditor::Wave::mouseUp(const juce::MouseEvent&){
 if(scrubbing){proc.endScratch(index);scrubbing=false;repaint();}
}
bool HuntericeRecordsM1AudioProcessorEditor::Wave::isInterestedInFileDrag(const juce::StringArray&files){
 for(const auto&path:files){const juce::File f(path);if(f.existsAsFile()&&f.hasFileExtension("wav;mp3;flac;aif;aiff;ogg;m4a"))return true;}
 return false;
}
void HuntericeRecordsM1AudioProcessorEditor::Wave::fileDragEnter(const juce::StringArray&,int,int){dragHover=true;repaint();}
void HuntericeRecordsM1AudioProcessorEditor::Wave::fileDragExit(const juce::StringArray&){dragHover=false;repaint();}
void HuntericeRecordsM1AudioProcessorEditor::Wave::filesDropped(const juce::StringArray&files,int,int){
 dragHover=false;
 for(const auto&path:files){const juce::File f(path);if(f.existsAsFile()&&f.hasFileExtension("wav;mp3;flac;aif;aiff;ogg;m4a")){if(onFileDrop)onFileDrop(f);break;}}
 repaint();
}

void HuntericeRecordsM1AudioProcessorEditor::RackPanel::paint(juce::Graphics&g){
 auto r=getLocalBounds().toFloat();
 g.setColour(juce::Colour(0xf20a1118));g.fillRoundedRectangle(r,13.0f);
 g.setColour(juce::Colour(0xff4c7184));g.drawRoundedRectangle(r.reduced(1.0f),13.0f,1.4f);
 g.setColour(juce::Colour(0x2244c5ec));g.fillRoundedRectangle(r.reduced(5.0f).removeFromTop(48.0f),8.0f);
}

void HuntericeRecordsM1AudioProcessorEditor::paint(juce::Graphics&g){
 g.fillAll(juce::Colours::black);
 if(chassis.isValid())g.drawImage(chassis,getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
}

void HuntericeRecordsM1AudioProcessorEditor::resized(){
 proc.setEditorSize(getWidth(),getHeight());
 // A single uniform scale is used for every element. The editor constrainer
 // preserves the chassis aspect ratio, so artwork and hit areas never distort.
 const float s=juce::jmin(getWidth()/W,getHeight()/H);
 const int ox=(getWidth()-juce::roundToInt(W*s))/2;
 const int oy=(getHeight()-juce::roundToInt(H*s))/2;
 auto b=[&](juce::Component&c,float x,float y,float w,float h){
  c.setBounds(ox+juce::roundToInt(x*s),oy+juce::roundToInt(y*s),
              juce::jmax(1,juce::roundToInt(w*s)),juce::jmax(1,juce::roundToInt(h*s)));
 };
 b(color,379,88,116,116);b(scratch,875,88,116,116);
 b(waveA,190,286,465,171);b(waveB,720,286,465,171);
 b(dButtonA,185,525,72,64);b(bpmA,267,530,76,52);b(downA,350,528,42,58);b(upA,398,528,42,58);b(mkA,448,525,70,64);
 b(dButtonB,842,525,72,64);b(bpmB,924,530,76,52);b(downB,1007,528,42,58);b(upB,1055,528,42,58);b(mkB,1105,525,70,64);
 b(mixA,193,615,86,86);b(panA,397,615,86,86);b(mixB,842,615,86,86);b(panB,1048,615,86,86);
 b(du,602,526,142,142);b(status,470,732,440,20);
 b(dPanel,430,155,516,420);

 // Scale typography and the D-rack's internal layout with the chassis too.
 const float fs=juce::jmax(8.0f,11.0f*s);
 bpmA.setFont(juce::Font(20.0f*s,juce::Font::bold));
 bpmB.setFont(juce::Font(20.0f*s,juce::Font::bold));
 status.setFont(juce::Font(fs));
 dTitle.setFont(juce::Font(19.0f*s,juce::Font::bold));
 dTitle.setBounds(juce::roundToInt(18*s),juce::roundToInt(12*s),juce::roundToInt(430*s),juce::roundToInt(34*s));
 dClose.setBounds(juce::roundToInt(466*s),juce::roundToInt(10*s),juce::roundToInt(34*s),juce::roundToInt(32*s));
 dEnableToggle.setBounds(juce::roundToInt(20*s),juce::roundToInt(54*s),juce::roundToInt(180*s),juce::roundToInt(28*s));
 dAutoToggle.setBounds(juce::roundToInt(220*s),juce::roundToInt(54*s),juce::roundToInt(180*s),juce::roundToInt(28*s));
 for(int i=0;i<7;++i){
  const int y=99+i*43;
  dLabels[size_t(i)].setBounds(juce::roundToInt(22*s),juce::roundToInt(y*s),juce::roundToInt(142*s),juce::roundToInt(27*s));
  dLabels[size_t(i)].setFont(juce::Font(fs,juce::Font::bold));
  dSliders[size_t(i)].setBounds(juce::roundToInt(166*s),juce::roundToInt(y*s),juce::roundToInt(326*s),juce::roundToInt(29*s));
  dSliders[size_t(i)].setTextBoxStyle(juce::Slider::TextBoxRight,false,juce::jmax(40,juce::roundToInt(64*s)),juce::jmax(16,juce::roundToInt(22*s)));
 }
}

void HuntericeRecordsM1AudioProcessorEditor::bindDPanel(int deck){
 selectedDeck=deck;const juce::String suffix=deck==0?"A":"B";
 dAttachments={};
 dEnableAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.parameters,"dEnable"+suffix,dEnableToggle);
 dAutoAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.parameters,"dAuto"+suffix,dAutoToggle);
 const std::array<juce::String,7>ids={"dThreshold","dRatio","dLow","dMid","dHigh","dLimit","dTransient"};
 for(size_t i=0;i<ids.size();++i)
  dAttachments[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.parameters,ids[i]+suffix,dSliders[i]);
 dTitle.setText("DECK "+suffix+"  /  D PROCESSING RACK",juce::dontSendNotification);
}

void HuntericeRecordsM1AudioProcessorEditor::showDPanel(int deck){
 bindDPanel(deck);dPanel.setVisible(true);dPanel.toFront(true);statusText("D RACK — "+juce::String(deck==0?"DECK A":"DECK B"));
}

void HuntericeRecordsM1AudioProcessorEditor::hideDPanel(){dPanel.setVisible(false);statusText("M-1 READY");}

void HuntericeRecordsM1AudioProcessorEditor::loadDroppedFile(int i,const juce::File&f){
 if(i<0||i>1||!f.existsAsFile())return;
 statusText("IMPORTING "+f.getFileName()+" INTO DECK "+juce::String(i==0?"A":"B")+"...");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 proc.loadTrackAsync(i,f,[safe,i,name=f.getFileName()](bool ok,juce::String e){
  if(safe)safe->statusText(ok?"LOADED: "+name+" | DETECTED "+juce::String(safe->proc.getDetectedBpm(i),1)+" BPM":"LOAD FAILED: "+e);
 });
}
void HuntericeRecordsM1AudioProcessorEditor::choose(int i){
 chooser=std::make_unique<juce::FileChooser>("Load audio",juce::File(),"*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg;*.m4a");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe,i](const juce::FileChooser&c){
  if(!safe) return;
  auto f=c.getResult();
  if(f==juce::File()) return;
  safe->proc.loadTrackAsync(i,f,[safe,i,name=f.getFileName()](bool ok,juce::String e){
   if(safe)safe->statusText(ok?"LOADED: "+name+" | DETECTED "+juce::String(safe->proc.getDetectedBpm(i),1)+" BPM":"LOAD FAILED: "+e);
  });
 });
}


void HuntericeRecordsM1AudioProcessorEditor::showDUMenu(){
 juce::PopupMenu menu;
 menu.addItem(1,"Separate Deck A");
 menu.addItem(2,"Separate Deck B");
 menu.addSeparator();
 menu.addItem(3,"Choose local htdemucs model folder...");
 menu.addItem(4,"Choose stems output folder...");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&du),[safe](int result){
  if(!safe)return;
  if(result==1)safe->runDU(0);
  else if(result==2)safe->runDU(1);
  else if(result==3)safe->chooseDUFolder(true);
  else if(result==4)safe->chooseDUFolder(false);
 });
}

void HuntericeRecordsM1AudioProcessorEditor::chooseDUFolder(bool chooseModelFolder){
 const auto initial=chooseModelFolder?duModelDirectory:duOutputDirectory;
 duChooser=std::make_unique<juce::FileChooser>(
     chooseModelFolder?"Select local htdemucs model folder":"Select DU stems output folder",
     initial,juce::String(),true);
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 duChooser->launchAsync(juce::FileBrowserComponent::openMode
     |juce::FileBrowserComponent::canSelectDirectories,[safe,chooseModelFolder](const juce::FileChooser& chooser){
  if(!safe)return;
  const auto folder=chooser.getResult();
  if(!folder.isDirectory())return;
  if(chooseModelFolder){
   safe->duModelDirectory=folder;
   safe->statusText("DU model folder set: "+folder.getFullPathName());
  }else{
   safe->duOutputDirectory=folder;
   safe->statusText("DU output folder set: "+folder.getFullPathName());
  }
 });
}

void HuntericeRecordsM1AudioProcessorEditor::runDU(int deck){
 if(!proc.getTrack(deck)){
  statusText("DU: load a track into Deck "+juce::String(deck==0?"A":"B")+" first.");
  return;
 }
 if(!duModelDirectory.isDirectory()
    ||!duModelDirectory.getChildFile("955717e8-8726e21a.th").existsAsFile()){
  statusText("DU: choose a folder containing the local htdemucs checkpoint first.");
  return;
 }
 if(!duOutputDirectory.isDirectory()&&!duOutputDirectory.createDirectory()){
  statusText("DU: could not create the stems output folder.");
  return;
 }
 statusText("DU: separating Deck "+juce::String(deck==0?"A":"B")+" offline. The editor will stay open.");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 proc.separateTrackAsync(deck,duModelDirectory,duOutputDirectory,[safe,deck](bool ok,juce::String message){
  if(safe)safe->statusText(ok?"DU COMPLETE — "+message:"DU FAILED — "+message);
 });
}

void HuntericeRecordsM1AudioProcessorEditor::statusText(juce::String s){status.setText(s,juce::dontSendNotification);}
void HuntericeRecordsM1AudioProcessorEditor::timerCallback(){
 proc.collectRetired();
 if(!bpmA.isBeingEdited())bpmA.setText(juce::String(proc.getBpm(0),1),juce::dontSendNotification);
 if(!bpmB.isBeingEdited())bpmB.setText(juce::String(proc.getBpm(1),1),juce::dontSendNotification);
 bpmA.setTooltip("Detected: "+juce::String(proc.getDetectedBpm(0),1)+" BPM | Target: "+juce::String(proc.getBpm(0),1)+" BPM");
 bpmB.setTooltip("Detected: "+juce::String(proc.getDetectedBpm(1),1)+" BPM | Target: "+juce::String(proc.getBpm(1),1)+" BPM");
 const auto* autoParam=proc.parameters.getRawParameterValue(selectedDeck==0?"dAutoA":"dAutoB");
 dSliders[0].setEnabled(autoParam==nullptr||autoParam->load()<0.5f);
 repaint();
}

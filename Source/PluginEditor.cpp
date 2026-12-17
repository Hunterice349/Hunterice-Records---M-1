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
  chassis(image(M1Assets::M1Chassis_jpg,M1Assets::M1Chassis_jpgSize)),
  duArt(image(M1Assets::ButtonDU_png,M1Assets::ButtonDU_pngSize)),
  dArt(image(M1Assets::ButtonD_png,M1Assets::ButtonD_pngSize)),
  mkArt(image(M1Assets::ButtonMK_png,M1Assets::ButtonMK_pngSize)),
  arrowLeftArt(image(M1Assets::ArrowDown_png,M1Assets::ArrowDown_pngSize)),
  arrowRightArt(image(M1Assets::ArrowUp_png,M1Assets::ArrowUp_pngSize)),
  color(image(M1Assets::DialColor_png,M1Assets::DialColor_pngSize),image(M1Assets::M1_knobs_atlas_png,M1Assets::M1_knobs_atlas_pngSize)),
  scratch(image(M1Assets::DialScratch_png,M1Assets::DialScratch_pngSize),image(M1Assets::M1_knobs_atlas_png,M1Assets::M1_knobs_atlas_pngSize)),
  mixA(image(M1Assets::DialMixA_png,M1Assets::DialMixA_pngSize),image(M1Assets::M1_knobs_atlas_png,M1Assets::M1_knobs_atlas_pngSize)),
  panA(image(M1Assets::DialPanA_png,M1Assets::DialPanA_pngSize),image(M1Assets::M1_knobs_atlas_png,M1Assets::M1_knobs_atlas_pngSize)),
  mixB(image(M1Assets::DialMixB_png,M1Assets::DialMixB_pngSize),image(M1Assets::M1_knobs_atlas_png,M1Assets::M1_knobs_atlas_pngSize)),
  panB(image(M1Assets::DialPanB_png,M1Assets::DialPanB_pngSize),image(M1Assets::M1_knobs_atlas_png,M1Assets::M1_knobs_atlas_pngSize)),
  waveA(p,0,image(M1Assets::TrackA_png,M1Assets::TrackA_pngSize)),
  waveB(p,1,image(M1Assets::TrackB_png,M1Assets::TrackB_pngSize)),
  bpmA(image(M1Assets::BPMScreen_png,M1Assets::BPMScreen_pngSize)),
  bpmB(image(M1Assets::BPMScreen_png,M1Assets::BPMScreen_pngSize)){
 const auto appData=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
     .getChildFile("Hunterice Records").getChildFile("M-1");
 const auto savedModelDirectory=proc.parameters.state.getProperty("duModelDirectory").toString();
 const auto savedOutputDirectory=proc.parameters.state.getProperty("duOutputDirectory").toString();
 const auto savedModelName=proc.parameters.state.getProperty("duModelName").toString();
 if(savedModelName=="htdemucs"||savedModelName=="htdemucs_6s")duModelName=savedModelName;
 duModelDirectory=savedModelDirectory.isNotEmpty()?juce::File(savedModelDirectory):appData.getChildFile("models");
 duOutputDirectory=savedOutputDirectory.isNotEmpty()?juce::File(savedOutputDirectory)
     :juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
         .getChildFile("Hunterice Records").getChildFile("M-1 Stems");
 const auto savedSize=proc.getEditorSize();
 setSize(savedSize.x,savedSize.y);setResizable(true,true);setResizeLimits(688,384,2064,1152);getConstrainer()->setFixedAspectRatio(W/H);
 panA.setRange(-1,1,.001);panB.setRange(-1,1,.001);
 for(auto*c:std::array<juce::Component*,8>{&color,&scratch,&mixA,&panA,&mixB,&panB,&waveA,&waveB})addAndMakeVisible(c);
 auto setSkin=[](juce::ImageButton&button,const juce::Image&skin){
  button.setImages(false,true,true,skin,1.0f,juce::Colours::transparentBlack,
                   skin,0.92f,juce::Colours::transparentBlack,
                   skin,0.82f,juce::Colours::transparentBlack);
 };
 for(auto*b:std::array<juce::ImageButton*,8>{&dButtonA,&dButtonB,&downA,&upA,&downB,&upB,&mkA,&mkB})
  addAndMakeVisible(b);
 setSkin(dButtonA,dArt);setSkin(dButtonB,dArt);
 setSkin(downA,arrowLeftArt);setSkin(downB,arrowLeftArt);
 setSkin(upA,arrowRightArt);setSkin(upB,arrowRightArt);
 setSkin(mkA,mkArt);setSkin(mkB,mkArt);
 dClose.setLookAndFeel(&buttonLookAndFeel);
 dButtonA.setTooltip("Open Deck A processing rack");dButtonB.setTooltip("Open Deck B processing rack");
 du.setImages(false,true,true,duArt,1,juce::Colours::transparentBlack,duArt,.9f,juce::Colours::transparentBlack,duArt,.8f,juce::Colours::transparentBlack);
 // Render the supplied DU artwork directly and keep the button visible.
 du.setDUChrome(false);addAndMakeVisible(du);
 for(auto*loop:std::array<juce::ToggleButton*,2>{&loopA,&loopB}){
  addAndMakeVisible(loop);loop->setColour(juce::ToggleButton::textColourId,juce::Colours::white);
 }
 loopA.setToggleState(proc.isLoopEnabled(0),juce::dontSendNotification);
 loopB.setToggleState(proc.isLoopEnabled(1),juce::dontSendNotification);
 loopA.onClick=[this]{proc.setLoopEnabled(0,loopA.getToggleState());};
 loopB.onClick=[this]{proc.setLoopEnabled(1,loopB.getToggleState());};
 for(auto*l:std::array<juce::Label*,3>{&bpmA,&bpmB,&status}){
  l->setJustificationType(juce::Justification::centred);l->setColour(juce::Label::textColourId,juce::Colours::white);addAndMakeVisible(l);
 }
 for(int deck=0;deck<2;++deck){
  auto*screen=deck==0?&bpmA:&bpmB;
  screen->setEditable(true,false,false);
  screen->setTooltip("Shared-duration alignment: A/B target BPMs jointly determine one common playback length. DAW tempo does not affect playback or Scratch.");
  screen->onEditorHide=[this,deck,screen]{
   auto t=screen->getText().trim().replace(",",".");
   const auto numericBody=(t.startsWithChar('+')||t.startsWithChar('-'))?t.substring(1):t;
   const bool hasDigits=numericBody.containsAnyOf("0123456789");
   const bool validDecimal=numericBody.retainCharacters(".").length()<=1;
   if(numericBody.isNotEmpty() && hasDigits && validDecimal
      && numericBody.containsOnly("0123456789."))
    proc.setBpm(deck,t.getDoubleValue());
   screen->setText(juce::String(proc.getBpm(deck),1),juce::dontSendNotification);
  };
 }
 bpmA.setColour(juce::Label::textColourId,juce::Colour(0xff65d9ff));bpmB.setColour(juce::Label::textColourId,juce::Colour(0xff65d9ff));
 const char*ids[]={"color","scratch","mixA","panA","mixB","panB"};
 juce::Slider*sl[]={&color,&scratch,&mixA,&panA,&mixB,&panB};
 for(int i=0;i<6;++i)attach[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.parameters,ids[i],*sl[i]);

 // The Scratch dial is a jog control, not merely a stored sensitivity value.
 // One full dial sweep moves the playback head by five seconds; the actual
 // playback velocity follows the speed of the user's hand movement.
 scratch.setGestureCallbacks(
  [this]{
   for(int deck=0;deck<2;++deck)
    if(proc.getTrack(deck))proc.beginScratch(deck,proc.position(deck));
  },
  [this](double delta,double elapsed){
   constexpr double travelSecondsPerFullSweep=5.0;
   const double movement=delta*travelSecondsPerFullSweep;
   const double velocity=movement/juce::jmax(0.001,elapsed);
   for(int deck=0;deck<2;++deck){
    if(!proc.getTrack(deck))continue;
    const double target=proc.position(deck)+movement;
    proc.updateScratch(deck,target,velocity);
   }
  },
  [this]{
   for(int deck=0;deck<2;++deck)
    if(proc.getTrack(deck))proc.endScratch(deck);
  });

 addAndMakeVisible(dPanel);dPanel.setVisible(false);dPanel.setAlwaysOnTop(true);
 addAndMakeVisible(stemPanel);stemPanel.setVisible(false);stemPanel.setAlwaysOnTop(true);
 stemTitle.setText("DU STEM MIXER",juce::dontSendNotification);
 stemTitle.setColour(juce::Label::textColourId,juce::Colour(0xffe9f4fb));
 stemTitle.setFont(juce::Font(juce::FontOptions(19.0f,juce::Font::bold)));stemPanel.addAndMakeVisible(stemTitle);
 style(stemClose);stemPanel.addAndMakeVisible(stemClose);stemClose.onClick=[this]{hideStemPanel();};
 style(stemExportButton);stemPanel.addAndMakeVisible(stemExportButton);
 stemExportButton.onClick=[this]{exportStemFiles();};
 const std::array<juce::String,6> dragNames={"DRAG DRUMS","DRAG BASS","DRAG OTHER","DRAG VOCALS","DRAG GUITAR","DRAG PIANO"};
 for(size_t i=0;i<6;++i){
  stemDragButtons[i].setButtonText(dragNames[i]);
  style(stemDragButtons[i]);
  stemDragButtons[i].setEnabled(false);
  stemPanel.addAndMakeVisible(stemDragButtons[i]);
  stemDragButtons[i].onClick=[this,i]{dragExportedStem(static_cast<int>(i));};
 }
 const std::array<juce::String,4> stemNames={"DRUMS","BASS","OTHER","VOCALS"};
 for(size_t i=0;i<4;++i){
  stemLabels[i].setText(stemNames[i],juce::dontSendNotification);
  stemLabels[i].setColour(juce::Label::textColourId,juce::Colour(0xffb7c8d4));
  stemLabels[i].setFont(juce::Font(juce::FontOptions(12.0f,juce::Font::bold)));stemPanel.addAndMakeVisible(stemLabels[i]);
  stemSliders[i].setSliderStyle(juce::Slider::LinearHorizontal);
  stemSliders[i].setRange(0.0,1.0,0.001);stemSliders[i].setTextBoxStyle(juce::Slider::TextBoxRight,false,64,22);
  stemSliders[i].setColour(juce::Slider::trackColourId,juce::Colour(0xff58b9db));
  stemSliders[i].setColour(juce::Slider::thumbColourId,juce::Colour(0xffe7f7ff));
  stemSliders[i].setColour(juce::Slider::textBoxTextColourId,juce::Colours::white);
  stemSliders[i].setColour(juce::Slider::textBoxBackgroundColourId,juce::Colour(0xff151b22));
  stemSliders[i].setColour(juce::Slider::textBoxOutlineColourId,juce::Colour(0xff354956));
  stemPanel.addAndMakeVisible(stemSliders[i]);
  stemMuteButtons[i].setButtonText("MUTE");stemMuteButtons[i].setColour(juce::ToggleButton::textColourId,juce::Colours::white);
  stemPanel.addAndMakeVisible(stemMuteButtons[i]);
  stemSoloButtons[i].setButtonText("SOLO");stemSoloButtons[i].setColour(juce::ToggleButton::textColourId,juce::Colours::white);
  stemPanel.addAndMakeVisible(stemSoloButtons[i]);
 }
 dTitle.setText("DECK PROCESSING",juce::dontSendNotification);
 dTitle.setColour(juce::Label::textColourId,juce::Colour(0xffe9f4fb));
 dTitle.setFont(juce::Font(juce::FontOptions(19.0f,juce::Font::bold)));dPanel.addAndMakeVisible(dTitle);
 style(dClose);dPanel.addAndMakeVisible(dClose);dClose.onClick=[this]{hideDPanel();};
 dEnableToggle.setColour(juce::ToggleButton::textColourId,juce::Colours::white);
 dAutoToggle.setColour(juce::ToggleButton::textColourId,juce::Colours::white);
 dPanel.addAndMakeVisible(dEnableToggle);dPanel.addAndMakeVisible(dAutoToggle);
 const std::array<juce::String,7>names={"COMP THRESHOLD","COMP RATIO","EQ LOW","EQ MID","EQ HIGH","LIMITER CEILING","TRANSIENT"};
 for(size_t i=0;i<dSliders.size();++i){
  dLabels[i].setText(names[i],juce::dontSendNotification);
  dLabels[i].setColour(juce::Label::textColourId,juce::Colour(0xffb7c8d4));
  dLabels[i].setFont(juce::Font(juce::FontOptions(11.0f,juce::Font::bold)));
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
 downA.onClick=[this]{proc.adjustBpm(0,-1.0);};upA.onClick=[this]{proc.adjustBpm(0,1.0);};
 downB.onClick=[this]{proc.adjustBpm(1,-1.0);};upB.onClick=[this]{proc.adjustBpm(1,1.0);};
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
 juce::Graphics&g,juce::Button&button,const juce::Colour&,bool hovered,bool){
 const float width=static_cast<float>(button.getWidth()),height=static_cast<float>(button.getHeight());
 auto face=juce::Rectangle<float>(2.0f,2.0f,width-4.0f,height-5.0f);
 const float animated=static_cast<float>(button.getProperties()
     .getWithDefault("m1PressDepth",0.0));
 const float depth=juce::jlimit(0.0f,1.0f,animated);
 const float pressOffset=2.0f*depth;
 g.setColour(juce::Colour(0xa9000000));g.fillRoundedRectangle(face.translated(0.0f,3.0f),7.0f);
 auto raised=face.translated(0.0f,pressOffset);
 const auto faceColour=juce::Colour(0xff20262e).interpolatedWith(juce::Colour(0xff11161c),depth);
 g.setColour(faceColour);g.fillRoundedRectangle(raised,5.0f);
 const auto outline=hovered?juce::Colour(0xff79dfff):juce::Colour(0xff596571);
 g.setColour(outline);
 g.drawRoundedRectangle(raised.reduced(0.5f),5.0f,1.0f);
}
void HuntericeRecordsM1AudioProcessorEditor::Dial::paint(juce::Graphics& g){
 auto bounds=getLocalBounds().toFloat().reduced(2.0f);
 if(bounds.isEmpty())return;
 const auto centre=bounds.getCentre();
 const float value=juce::jlimit(0.0f,1.0f,static_cast<float>(
     (getValue()-getMinimum())/juce::jmax(0.0001,getMaximum()-getMinimum())));
 // Each control owns its own supplied artwork. Rotate the physical dial face
 // through the standard left-minimum / right-maximum travel range.
 if(skinImage.isValid()){
  const float angle=(value-0.5f)*3.0f*juce::MathConstants<float>::halfPi;
  g.saveState();
  g.addTransform(juce::AffineTransform::rotation(angle,centre.x,centre.y));
  g.drawImageWithin(skinImage,0,0,getWidth(),getHeight(),
                    juce::RectanglePlacement::centred);
  g.restoreState();
  return;
 }
 // Every parameter reuses the same physical knob skin and shared 3D frame sequence.
 // Only the attached parameter value changes; the visual design stays identical.
 constexpr int tile=96, framesOnRow=4;
 if(meshAtlas.isValid()
    && meshAtlas.getWidth()>=tile*framesOnRow
    && meshAtlas.getHeight()>=tile*6){
  const int frame=juce::jlimit(0,18,juce::roundToInt(value*18.0f));
  const int column=frame%framesOnRow;
  const int row=frame/framesOnRow;
  auto frameImage=meshAtlas.getClippedImage({column*tile,row*tile,tile,tile});
  if(frameImage.isValid()){
   g.drawImageWithin(frameImage,0,0,getWidth(),getHeight(),
                     juce::RectanglePlacement::centred);
   return;
  }
 }
 // Neutral placeholder until the individually named knob artwork is supplied.
 const float diameter=juce::jmin(bounds.getWidth(),bounds.getHeight());
 auto shell=juce::Rectangle<float>(diameter,diameter).withCentre(centre);
 g.setColour(juce::Colour(0xd9000000));g.fillEllipse(shell.translated(0.0f,diameter*0.04f));
 g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe7eaec),centre.x,shell.getY(),
                                        juce::Colour(0xff252a2e),centre.x,shell.getBottom(),false));
 g.fillEllipse(shell);
 const float angle=-1.5f*juce::MathConstants<float>::halfPi+
                   value*3.0f*juce::MathConstants<float>::halfPi;
 juce::Path pointer;
 pointer.startNewSubPath(centre.x+std::cos(angle)*diameter*.18f,
                         centre.y+std::sin(angle)*diameter*.18f);
 pointer.lineTo(centre.x+std::cos(angle)*diameter*.39f,
                centre.y+std::sin(angle)*diameter*.39f);
 g.setColour(juce::Colours::black);
 g.strokePath(pointer,juce::PathStrokeType(juce::jmax(2.0f,diameter*.045f),
      juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}
void HuntericeRecordsM1AudioProcessorEditor::Dial::mouseDoubleClick(const juce::MouseEvent&){
 valueEditor.setText(juce::String(getValue(),3),juce::dontSendNotification);
 valueEditor.setBounds(getLocalBounds().withSizeKeepingCentre(76,24));
 valueEditor.setVisible(true);valueEditor.toFront(true);valueEditor.showEditor();
}

void HuntericeRecordsM1AudioProcessorEditor::Dial::mouseDown(const juce::MouseEvent& e){
 juce::Slider::mouseDown(e);
 gestureActive=true;
 previousGestureValue=getValue();
 lastGestureTimeMs=juce::Time::getMillisecondCounterHiRes();
 if(onGestureStart)onGestureStart();
}

void HuntericeRecordsM1AudioProcessorEditor::Dial::valueChanged(){
 juce::Slider::valueChanged();
 if(!gestureActive||!onGestureMove)return;
 const double now=juce::Time::getMillisecondCounterHiRes();
 const double elapsed=juce::jmax(0.001,(now-lastGestureTimeMs)/1000.0);
 const double current=getValue();
 const double delta=current-previousGestureValue;
 if(std::abs(delta)>1.0e-7)onGestureMove(delta,elapsed);
 previousGestureValue=current;
 lastGestureTimeMs=now;
}

void HuntericeRecordsM1AudioProcessorEditor::Dial::mouseUp(const juce::MouseEvent& e){
 juce::Slider::mouseUp(e);
 if(gestureActive){
  gestureActive=false;
  if(onGestureEnd)onGestureEnd();
 }
}

void HuntericeRecordsM1AudioProcessorEditor::Wave::paint(juce::Graphics&g){
 auto r=getLocalBounds().toFloat();
 // The supplied Track A/B image already contains the complete screen bezel.
 if(screenSkin.isValid())
  g.drawImageWithin(screenSkin,0,0,getWidth(),getHeight(),juce::RectanglePlacement::stretchToFit);
 else{g.setColour(juce::Colour(0xff080d14));g.fillRect(getLocalBounds());}
 auto display=r.reduced(r.getWidth()*0.055f,r.getHeight()*0.19f);
 g.saveState();g.reduceClipRegion(display.toNearestInt());
 g.setColour(juce::Colour(0xff111a25));g.fillRect(display);
 g.setColour(juce::Colour(0xff24303c).withAlpha(0.55f));
 for(int i=1;i<8;++i){const float x=display.getX()+display.getWidth()*i/8.0f;g.drawVerticalLine(juce::roundToInt(x),display.getY(),display.getBottom());}
 for(int i=1;i<4;++i){const float y=display.getY()+display.getHeight()*i/4.0f;g.drawHorizontalLine(juce::roundToInt(y),display.getX(),display.getRight());}
 auto t=proc.getTrack(index);
 if(displayCleared){
  g.setColour(juce::Colour(0xff8795a3).withAlpha(0.65f));
  g.drawFittedText("DISPLAY CLEARED  ·  RIGHT-CLICK TO RESTORE",display.toNearestInt(),juce::Justification::centred,1);
 }else if(!t||t->peaks.empty()){
  g.setColour(juce::Colour(0xffaab7c4));
  g.drawFittedText(index==0?"LOAD TRACK A":"LOAD TRACK B",display.toNearestInt(),juce::Justification::centred,1);
 }else{
  float h=index==0?.57f:.78f;
  h=std::fmod(h+proc.parameters.getRawParameterValue("color")->load()*.4f,1.0f);
  g.setColour(juce::Colour::fromHSV(h,.92f,1,1));
  const float cy=display.getCentreY(),hh=display.getHeight()*.40f;juce::Path p;
  for(size_t i=0;i<t->peaks.size();++i){
   const float x=display.getX()+display.getWidth()*static_cast<float>(i)/static_cast<float>(juce::jmax<size_t>(1,t->peaks.size()-1));
   const float y=t->peaks[i]*hh;
   p.startNewSubPath(x,cy-y);p.lineTo(x,cy+y);
  }
  g.strokePath(p,juce::PathStrokeType(1.5f));
  const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
  if(duration>0.0){
   const float fraction=static_cast<float>(juce::jlimit(0.0,1.0,proc.position(index)/duration));
   const float x=display.getX()+fraction*display.getWidth();
   g.setColour(juce::Colour(0xff58dfff).withAlpha(.22f));
   g.fillRect(x-2.0f,display.getY()+2.0f,4.0f,display.getHeight()-4.0f);
   g.setColour(juce::Colour(0xffb9f4ff));
   g.drawVerticalLine(juce::roundToInt(x),display.getY()+1.0f,display.getBottom()-1.0f);
   juce::Path marker;marker.startNewSubPath(x-5.0f,display.getY()+1.0f);
   marker.lineTo(x+5.0f,display.getY()+1.0f);marker.lineTo(x,display.getY()+9.0f);marker.closeSubPath();
   g.fillPath(marker);
  }
 }
 g.restoreState();
 if(dragHover){
  g.setColour(juce::Colour(0xff62d9ff).withAlpha(.16f));g.fillRoundedRectangle(r.reduced(2.0f),7.0f);
  g.setColour(juce::Colour(0xff8be7ff));g.drawRoundedRectangle(r.reduced(2.0f),7.0f,2.0f);
  g.drawFittedText("DROP AUDIO TO LOAD",getLocalBounds(),juce::Justification::centred,1);
 }
}
void HuntericeRecordsM1AudioProcessorEditor::Wave::mouseDown(const juce::MouseEvent&e){
 if(e.mods.isPopupMenu()){
  juce::PopupMenu menu;
  menu.addItem(1,displayCleared?"Restore waveform display":"Clear waveform display");
  menu.addSeparator();
  menu.addItem(2,"Remove loaded sample from this deck",proc.getTrack(index)!=nullptr);
  juce::Component::SafePointer<Wave> safe(this);
  menu.showMenuAsync(juce::PopupMenu::Options(),[safe](int result){
   if(!safe)return;
   if(result==1){safe->displayCleared=!safe->displayCleared;safe->repaint();}
   else if(result==2){
    safe->proc.clearTrack(safe->index);
    safe->displayCleared=false;
    safe->repaint();
   }
  });
  return;
 }
 auto t=proc.getTrack(index);
 if(!t){if(onEmptyClick)onEmptyClick();return;}
 if(!e.mods.isLeftButtonDown()||getWidth()<=0)return;
 const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
 const double target=juce::jlimit(0.0,duration,e.position.x/getWidth()*duration);
 // Start a scratch gesture anywhere on the waveform, not only when the user
 // manages to grab the narrow playhead hit-zone. A click still behaves as a
 // seek because mouseUp commits the selected position and resumes playback.
 displayCleared=false;
 scrubbing=true;lastScrubSeconds=target;
 lastScrubTimeMs=juce::Time::getMillisecondCounterHiRes();
 proc.beginScratch(index,target);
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
 g.fillAll(juce::Colour(0xff070a0e));
 const auto canvas=getLocalBounds().toFloat();
 if(canvas.isEmpty())return;

 // A single, scalable enclosure treatment sits behind the existing chassis
 // artwork. It adds a physical lower shadow, machined perimeter and restrained
 // top-edge reflection without changing any child bounds or hit targets.
 const auto body=canvas.reduced(5.0f);
 const auto shadow=body.translated(0.0f,5.0f);
 g.setColour(juce::Colour(0xe0000000));
 g.fillRoundedRectangle(shadow,9.0f);

 g.setGradientFill(juce::ColourGradient(
     juce::Colour(0xffaeb8bf),body.getX(),body.getY(),
     juce::Colour(0xff171e25),body.getRight(),body.getBottom(),false));
 g.fillRoundedRectangle(body,9.0f);

 const auto artwork=body.reduced(2.5f);
 if(chassis.isValid()){
  g.saveState();
  juce::Path clip;
  clip.addRoundedRectangle(artwork,6.5f);
  g.reduceClipRegion(clip);
  g.drawImage(chassis,artwork,juce::RectanglePlacement::stretchToFit);
  g.restoreState();
 }

 g.setColour(juce::Colour(0xff05080b));
 g.drawRoundedRectangle(artwork,6.5f,1.1f);
 auto innerLip=artwork.reduced(1.7f);
 g.setColour(juce::Colour(0x667f9aa8));
 g.drawRoundedRectangle(innerLip,5.0f,0.65f);

 // Fine highlights are intentionally limited to the upper and lower rails;
 // the supplied wood and black-metal surfaces remain visually unobstructed.
 g.setColour(juce::Colour(0x557f9aa8));
 g.drawLine(body.getX()+12.0f,body.getY()+1.2f,
            body.getRight()-12.0f,body.getY()+1.2f,1.0f);
 g.setColour(juce::Colour(0x77000000));
 g.drawLine(body.getX()+12.0f,body.getBottom()-1.2f,
            body.getRight()-12.0f,body.getBottom()-1.2f,1.2f);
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
 b(color,374,83,126,126);b(scratch,870,83,126,126);
 b(waveA,190,286,465,171);b(waveB,720,286,465,171);
 b(loopA,280,468,86,38);b(loopB,1010,468,86,38);
 b(dButtonA,185,525,72,64);b(bpmA,267,530,76,52);b(downA,350,528,42,58);b(upA,398,528,42,58);b(mkA,448,525,70,64);
 b(dButtonB,842,525,72,64);b(bpmB,924,530,76,52);b(downB,1007,528,42,58);b(upB,1055,528,42,58);b(mkB,1105,525,70,64);
 b(mixA,188,610,96,96);b(panA,392,610,96,96);b(mixB,837,610,96,96);b(panB,1043,610,96,96);
 b(du,602,526,142,142);b(status,470,732,440,20);
 b(dPanel,430,155,516,420);b(stemPanel,438,170,520,420);

 // Scale typography and the D-rack's internal layout with the chassis too.
 const float fs=juce::jmax(8.0f,11.0f*s);
 bpmA.setFont(juce::Font(juce::FontOptions(20.0f*s,juce::Font::bold)));
 bpmB.setFont(juce::Font(juce::FontOptions(20.0f*s,juce::Font::bold)));
 status.setFont(juce::Font(juce::FontOptions(fs)));
 dTitle.setFont(juce::Font(juce::FontOptions(19.0f*s,juce::Font::bold)));
 dTitle.setBounds(juce::roundToInt(18*s),juce::roundToInt(12*s),juce::roundToInt(430*s),juce::roundToInt(34*s));
 dClose.setBounds(juce::roundToInt(466*s),juce::roundToInt(10*s),juce::roundToInt(34*s),juce::roundToInt(32*s));
 dEnableToggle.setBounds(juce::roundToInt(20*s),juce::roundToInt(54*s),juce::roundToInt(180*s),juce::roundToInt(28*s));
 dAutoToggle.setBounds(juce::roundToInt(220*s),juce::roundToInt(54*s),juce::roundToInt(180*s),juce::roundToInt(28*s));
 stemTitle.setFont(juce::Font(juce::FontOptions(19.0f*s,juce::Font::bold)));
 stemTitle.setBounds(juce::roundToInt(18*s),juce::roundToInt(12*s),juce::roundToInt(420*s),juce::roundToInt(34*s));
 stemClose.setBounds(juce::roundToInt(450*s),juce::roundToInt(10*s),juce::roundToInt(34*s),juce::roundToInt(32*s));
 stemExportButton.setBounds(juce::roundToInt(20*s),juce::roundToInt(322*s),juce::roundToInt(472*s),juce::roundToInt(30*s));
 for(int i=0;i<6;++i)
  stemDragButtons[static_cast<size_t>(i)].setBounds(juce::roundToInt((20+i*78)*s),juce::roundToInt(362*s),juce::roundToInt(74*s),juce::roundToInt(32*s));
 for(int i=0;i<4;++i){
  const int y=88+i*62;
  stemLabels[static_cast<size_t>(i)].setBounds(juce::roundToInt(24*s),juce::roundToInt(y*s),juce::roundToInt(90*s),juce::roundToInt(28*s));
  stemLabels[static_cast<size_t>(i)].setFont(juce::Font(juce::FontOptions(fs,juce::Font::bold)));
  stemSliders[static_cast<size_t>(i)].setBounds(juce::roundToInt(116*s),juce::roundToInt(y*s),juce::roundToInt(255*s),juce::roundToInt(30*s));
  stemSliders[static_cast<size_t>(i)].setTextBoxStyle(juce::Slider::TextBoxRight,false,juce::jmax(40,juce::roundToInt(58*s)),juce::jmax(16,juce::roundToInt(22*s)));
  stemMuteButtons[static_cast<size_t>(i)].setBounds(juce::roundToInt(376*s),juce::roundToInt(y*s),juce::roundToInt(62*s),juce::roundToInt(30*s));
  stemSoloButtons[static_cast<size_t>(i)].setBounds(juce::roundToInt(440*s),juce::roundToInt(y*s),juce::roundToInt(52*s),juce::roundToInt(30*s));
 }
 for(int i=0;i<7;++i){
  const int y=99+i*43;
  dLabels[size_t(i)].setBounds(juce::roundToInt(22*s),juce::roundToInt(y*s),juce::roundToInt(142*s),juce::roundToInt(27*s));
  dLabels[size_t(i)].setFont(juce::Font(juce::FontOptions(fs,juce::Font::bold)));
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
void HuntericeRecordsM1AudioProcessorEditor::showStemPanel(int deck){
 const auto loadedStemSet=proc.getStemSet(deck);
 if(!loadedStemSet){statusText("No separated stems are loaded for this deck.");return;}
 stemDeck=deck;stemAttachments={};stemMuteAttachments={};stemSoloAttachments={};
 for(size_t i=0;i<6;++i){
  exportedStemFiles[i]=juce::File();
  stemDragButtons[i].setEnabled(false);
 }
 const auto sourceStemFolder=juce::File(loadedStemSet->directory);
 const std::array<juce::String,6> rawStemNames={"drums","bass","other","vocals","guitar","piano"};
 for(size_t i=0;i<rawStemNames.size();++i){
  exportedStemFiles[i]=sourceStemFolder.getChildFile(rawStemNames[i]+".wav");
  stemDragButtons[i].setEnabled(exportedStemFiles[i].existsAsFile());
 }
 const juce::String suffix=deck==0?"A":"B";
 const std::array<juce::String,4> names={"Drums","Bass","Other","Vocals"};
 for(size_t i=0;i<4;++i){
  stemAttachments[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.parameters,"stem"+names[i]+suffix,stemSliders[i]);
  stemMuteAttachments[i]=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.parameters,"stemMute"+names[i]+suffix,stemMuteButtons[i]);
  stemSoloAttachments[i]=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.parameters,"stemSolo"+names[i]+suffix,stemSoloButtons[i]);
 }
 stemTitle.setText("DECK "+suffix+"  /  FOUR-STEM MIXER",juce::dontSendNotification);
 dPanel.setVisible(false);stemPanel.setVisible(true);stemPanel.toFront(true);
 statusText("DU STEM MIXER — DECK "+suffix);
}
void HuntericeRecordsM1AudioProcessorEditor::hideStemPanel(){stemPanel.setVisible(false);statusText("M-1 READY");}

void HuntericeRecordsM1AudioProcessorEditor::exportStemFiles(){
 if(!proc.getStemSet(stemDeck)){statusText("DU EXPORT: no loaded stem set for this deck.");return;}
 stemExportButton.setEnabled(false);
 for(size_t i=0;i<4;++i)stemDragButtons[i].setEnabled(false);
 statusText("DU EXPORT: rendering four processed WAV stems with MK, shared BPM, Stem Mixer, D Rack, Color, Mix and Pan...");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 const int deck=stemDeck;
 proc.exportProcessedStemsAsync(deck,duOutputDirectory,[safe,deck](bool ok,juce::String message){
  if(!safe)return;
  safe->stemExportButton.setEnabled(true);
  if(!ok){safe->statusText("DU EXPORT FAILED — "+message);return;}
  const juce::String suffix=deck==0?"A":"B";
  const auto folder=safe->duOutputDirectory.getChildFile("M-1 Deck "+suffix+" Processed");
  const juce::StringArray names={"Drums","Bass","Other","Vocals"};
  bool allExist=true;
  for(int i=0;i<4;++i){
   safe->exportedStemFiles[static_cast<size_t>(i)]=folder.getChildFile("Deck_"+suffix+"_"+names[i]+"_Processed.wav");
   const bool exists=safe->exportedStemFiles[static_cast<size_t>(i)].existsAsFile();
   safe->stemDragButtons[static_cast<size_t>(i)].setEnabled(exists);
   allExist=allExist&&exists;
  }
  safe->statusText(allExist?"DU EXPORT READY — drag each processed stem button directly into your DAW.": "DU EXPORT WARNING — one or more WAV files are missing.");
 });
}
void HuntericeRecordsM1AudioProcessorEditor::dragExportedStem(int index){
 if(index<0||index>=6)return;
 const auto file=exportedStemFiles[static_cast<size_t>(index)];
 if(!file.existsAsFile()){statusText("Export this deck's processed stems first.");return;}
 juce::StringArray files;files.add(file.getFullPathName());
 juce::DragAndDropContainer::performExternalDragDropOfFiles(files,false,this);
}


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
 menu.addItem(5,"Open Deck A Stem Mixer",proc.getStemSet(0)!=nullptr);
 menu.addItem(6,"Open Deck B Stem Mixer",proc.getStemSet(1)!=nullptr);
 menu.addItem(7,"Cancel running DU separation");
 menu.addSeparator();
 menu.addItem(8,"Standard — 4 stems (Drums, Bass, Other, Vocals)",true,duModelName=="htdemucs");
 menu.addItem(9,"Advanced — 6 stems (+ Guitar, Piano)",true,duModelName=="htdemucs_6s");
 menu.addSeparator();
 menu.addItem(3,"Choose local Demucs model folder...");
 menu.addItem(4,"Choose stems output folder...");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&du),[safe](int result){
  if(!safe)return;
  if(result==1)safe->runDU(0);
  else if(result==2)safe->runDU(1);
  else if(result==5)safe->showStemPanel(0);
  else if(result==6)safe->showStemPanel(1);
  else if(result==7){safe->proc.cancelSeparation();safe->statusText("DU CANCELLATION REQUESTED — stopping the offline separation safely...");}
  else if(result==8||result==9){
   safe->duModelName=result==8?"htdemucs":"htdemucs_6s";
   safe->proc.parameters.state.setProperty("duModelName",safe->duModelName,nullptr);
   safe->statusText(safe->duModelName=="htdemucs"
       ?"DU MODE: Standard — four stems."
       :"DU MODE: Advanced — six stems, including guitar and piano.");
  }
  else if(result==3)safe->chooseDUFolder(true);
  else if(result==4)safe->chooseDUFolder(false);
 });
}

void HuntericeRecordsM1AudioProcessorEditor::chooseDUFolder(bool chooseModelFolder){
 const auto initial=chooseModelFolder?duModelDirectory:duOutputDirectory;
 duChooser=std::make_unique<juce::FileChooser>(
     chooseModelFolder?"Select local Demucs model folder":"Select DU stems output folder",
     initial,juce::String(),true);
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 duChooser->launchAsync(juce::FileBrowserComponent::openMode
     |juce::FileBrowserComponent::canSelectDirectories,[safe,chooseModelFolder](const juce::FileChooser& selectedFolderChooser){
  if(!safe)return;
  const auto folder=selectedFolderChooser.getResult();
  if(!folder.isDirectory())return;
  if(chooseModelFolder){
   safe->duModelDirectory=folder;
   safe->proc.parameters.state.setProperty("duModelDirectory",folder.getFullPathName(),nullptr);
   safe->statusText("DU model folder set: "+folder.getFullPathName());
  }else{
   safe->duOutputDirectory=folder;
   safe->proc.parameters.state.setProperty("duOutputDirectory",folder.getFullPathName(),nullptr);
   safe->statusText("DU output folder set: "+folder.getFullPathName());
  }
 });
}

void HuntericeRecordsM1AudioProcessorEditor::runDU(int deck){
 if(!proc.getTrack(deck)){
  statusText("DU: load a track into Deck "+juce::String(deck==0?"A":"B")+" first.");
  return;
 }
 const auto checkpoint=duModelName=="htdemucs_6s"
     ?"5c90dfd2-34c22ccb.th":"955717e8-8726e21a.th";
 if(!duModelDirectory.isDirectory()
    ||!duModelDirectory.getChildFile(checkpoint).existsAsFile()){
  const auto message="The selected "+juce::String(duModelName=="htdemucs_6s"?"Advanced":"Standard")
      +" mode cannot start because its offline Demucs checkpoint is missing:\n\n"
      +duModelDirectory.getChildFile(checkpoint).getFullPathName()
      +"\n\nUse DU > Choose local Demucs model folder and select the folder that contains this .th file. "
      +"No WAV files can be generated until the real model is installed.";
  statusText("DU NOT STARTED — local Demucs model checkpoint is missing.");
  juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"DU model is missing",message);
  return;
 }
 if(!duOutputDirectory.isDirectory()&&!duOutputDirectory.createDirectory()){
  statusText("DU: could not create the stems output folder.");
  return;
 }
 const auto sourceTrack=proc.getTrack(deck);
 const auto sourcePath=sourceTrack->path;
 const auto outputDirectory=duOutputDirectory;
 statusText("DU: separating Deck "+juce::String(deck==0?"A":"B")+" offline with "
     +juce::String(duModelName=="htdemucs_6s"?"Advanced 6-stem":"Standard 4-stem")
     +". The editor will stay open.");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 const auto selectedModel=duModelName;
 proc.separateTrackAsync(deck,duModelDirectory,outputDirectory,selectedModel,[safe,deck,sourceTrack,sourcePath,outputDirectory,selectedModel](bool ok,juce::String message){
  if(!safe)return;
  if(!ok){safe->statusText("DU FAILED — "+message);return;}
  const auto currentTrack=safe->proc.getTrack(deck);
  if(!currentTrack||currentTrack!=sourceTrack){
   safe->statusText("DU COMPLETE — original stems saved, but the deck source changed; they were not loaded.");
   return;
  }
  const auto folder=outputDirectory.getChildFile(juce::File(sourcePath).getFileNameWithoutExtension());
  safe->statusText(selectedModel=="htdemucs_6s"
      ?"DU COMPLETE — loading four mixer stems; guitar and piano remain available as direct WAV drag sources..."
      :"DU COMPLETE — validating and loading four stems...");
  safe->proc.loadStemSetAsync(deck,folder,[safe,deck,sourceTrack,sourcePath,message](bool loaded,juce::String error){
   if(!safe)return;
   const auto latestTrack=safe->proc.getTrack(deck);
   if(!latestTrack||latestTrack!=sourceTrack){
    safe->statusText("DU STEM LOAD CANCELLED — deck source changed.");
    return;
   }
   if(loaded){
    safe->showStemPanel(deck);
    safe->statusText("DU READY — "+message+" | Raw WAV stem buttons are ready below.");
   }else{
    safe->statusText("DU STEM LOAD FAILED — "+error);
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
        "DU stem loading failed",error);
   }
  });
 });
}

void HuntericeRecordsM1AudioProcessorEditor::statusText(juce::String s){status.setText(s,juce::dontSendNotification);}
void HuntericeRecordsM1AudioProcessorEditor::timerCallback(){
 proc.collectRetired();
 if(!bpmA.isBeingEdited())bpmA.setText(juce::String(proc.getBpm(0),1),juce::dontSendNotification);
 if(!bpmB.isBeingEdited())bpmB.setText(juce::String(proc.getBpm(1),1),juce::dontSendNotification);
 const bool dawSync=proc.isHostBpmAvailable();
 bpmA.setEditable(true,false,false);bpmB.setEditable(true,false,false);
 downA.setEnabled(true);upA.setEnabled(true);downB.setEnabled(true);upB.setEnabled(true);
 const auto syncLabel=dawSync?"DAW SYNC":"PLUGIN BPM — DAW INDEPENDENT";
 bpmA.setTooltip(juce::String(syncLabel)+" | Shared A/B duration | Detected: "+juce::String(proc.getDetectedBpm(0),1)+" BPM | Target: "+juce::String(proc.getBpm(0),1)+" BPM");
 bpmB.setTooltip(juce::String(syncLabel)+" | Shared A/B duration | Detected: "+juce::String(proc.getDetectedBpm(1),1)+" BPM | Target: "+juce::String(proc.getBpm(1),1)+" BPM");
 const auto* autoParam=proc.parameters.getRawParameterValue(selectedDeck==0?"dAutoA":"dAutoB");
 dSliders[0].setEnabled(autoParam==nullptr||autoParam->load()<0.5f);
 repaint();
}

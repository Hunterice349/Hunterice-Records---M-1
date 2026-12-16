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
  dArt(image(M1Assets::ButtonD_png,M1Assets::ButtonD_pngSize)),
  mkArt(image(M1Assets::ButtonMK_png,M1Assets::ButtonMK_pngSize)),
  arrowLeftArt(image(M1Assets::ArrowLeft_png,M1Assets::ArrowLeft_pngSize)),
  arrowRightArt(image(M1Assets::ArrowRight_png,M1Assets::ArrowRight_pngSize)),
  color(image(M1Assets::KnobColor_png,M1Assets::KnobColor_pngSize)),
  scratch(image(M1Assets::KnobScratch_png,M1Assets::KnobScratch_pngSize)),
  mixA(image(M1Assets::KnobMixA_png,M1Assets::KnobMixA_pngSize)),
  panA(image(M1Assets::KnobPanA_png,M1Assets::KnobPanA_pngSize)),
  mixB(image(M1Assets::KnobMixB_png,M1Assets::KnobMixB_pngSize)),
  panB(image(M1Assets::KnobPanB_png,M1Assets::KnobPanB_pngSize)),
  waveA(p,0,image(M1Assets::WaveA_png,M1Assets::WaveA_pngSize)),
  waveB(p,1,image(M1Assets::WaveB_png,M1Assets::WaveB_pngSize)),
  bpmA(image(M1Assets::BpmScreen_png,M1Assets::BpmScreen_pngSize)),
  bpmB(image(M1Assets::BpmScreen_png,M1Assets::BpmScreen_pngSize)){
 const auto appData=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
     .getChildFile("Hunterice Records").getChildFile("M-1");
 const auto savedModelDirectory=proc.parameters.state.getProperty("duModelDirectory").toString();
 const auto savedOutputDirectory=proc.parameters.state.getProperty("duOutputDirectory").toString();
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

 dPanel.setVisible(false);addAndMakeVisible(dPanel);dPanel.setAlwaysOnTop(true);
 stemPanel.setVisible(false);addAndMakeVisible(stemPanel);stemPanel.setAlwaysOnTop(true);
 stemTitle.setText("DU STEM MIXER",juce::dontSendNotification);
 stemTitle.setColour(juce::Label::textColourId,juce::Colour(0xffe9f4fb));
 stemTitle.setFont(juce::Font(juce::FontOptions(19.0f,juce::Font::bold)));stemPanel.addAndMakeVisible(stemTitle);
 style(stemClose);stemPanel.addAndMakeVisible(stemClose);stemClose.onClick=[this]{hideStemPanel();};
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
 auto bounds=getLocalBounds().toFloat().reduced(3.0f);
 if(bounds.isEmpty())return;
 const float diameter=juce::jmin(bounds.getWidth(),bounds.getHeight());
 const auto centre=bounds.getCentre();
 const float value=juce::jlimit(0.0f,1.0f,static_cast<float>(
     (getValue()-getMinimum())/juce::jmax(0.0001,getMaximum()-getMinimum())));
 const float startAngle=-2.35619449f;
 const float angle=juce::jmap(value,startAngle,2.35619449f);
 const float radius=diameter*0.5f;
 auto circle=[&](float d){return juce::Rectangle<float>(d,d).withCentre(centre);};

 // Layered JUCE rendering gives the supplied control skins physical depth
 // without a real-time 3D context: cast shadow, machined outer shell,
 // bevelled metal rim, inset face, and a raised central hub.
 const auto shadow=circle(diameter*0.98f).translated(0.0f,diameter*0.045f);
 g.setColour(juce::Colour(0xd9000000));
 g.fillEllipse(shadow);

 auto shell=circle(diameter*0.96f);
 g.setGradientFill(juce::ColourGradient(
     juce::Colour(0xff87939c),centre.x, shell.getY(),
     juce::Colour(0xff10161c),centre.x,shell.getBottom(),false));
 g.fillEllipse(shell);
 g.setColour(juce::Colour(0xff05080b));
 g.drawEllipse(shell.reduced(0.7f),diameter*0.025f);

 auto rim=circle(diameter*0.865f);
 g.setGradientFill(juce::ColourGradient(
     juce::Colour(0xfff0f4f6),rim.getX(),rim.getY(),
     juce::Colour(0xff343e47),rim.getRight(),rim.getBottom(),false));
 g.fillEllipse(rim);
 g.setColour(juce::Colour(0xff0a0e12));
 g.drawEllipse(rim.reduced(diameter*0.012f),diameter*0.012f);

 auto face=circle(diameter*0.785f);
 g.setColour(juce::Colour(0xff080c10));
 g.fillEllipse(face.translated(0.0f,diameter*0.012f));
 if(image.isValid()){
  g.saveState();
  juce::Path clip;clip.addEllipse(face);
  g.reduceClipRegion(clip);
  g.drawImageWithin(image,juce::roundToInt(face.getX()),juce::roundToInt(face.getY()),
                    juce::roundToInt(face.getWidth()),juce::roundToInt(face.getHeight()),
                    juce::RectanglePlacement::centred);
  g.restoreState();
 }else{
  g.setGradientFill(juce::ColourGradient(
      juce::Colour(0xffaeb9c2),centre.x,face.getY(),
      juce::Colour(0xff252d35),centre.x,face.getBottom(),false));
  g.fillEllipse(face);
 }

 // Fine radial machining marks make the knob read as a physical component.
 const float tickInner=diameter*0.405f,tickOuter=diameter*0.445f;
 for(int i=0;i<=10;++i){
  const float a=juce::jmap(static_cast<float>(i)/10.0f,startAngle,2.35619449f);
  juce::Path tick;
  tick.startNewSubPath(centre.x+std::cos(a)*tickInner,centre.y+std::sin(a)*tickInner);
  tick.lineTo(centre.x+std::cos(a)*tickOuter,centre.y+std::sin(a)*tickOuter);
  g.setColour(i==0||i==10?juce::Colour(0xffb5c3cc):juce::Colour(0xff596773));
  g.strokePath(tick,juce::PathStrokeType(i%5==0?1.8f:1.0f));
 }

 // Raised centre cap with a restrained cool highlight.
 auto hub=circle(diameter*0.27f);
 g.setColour(juce::Colour(0xff080c10));
 g.fillEllipse(hub.translated(0.0f,diameter*0.012f));
 auto hubFace=hub.reduced(diameter*0.012f);
 g.setGradientFill(juce::ColourGradient(
     juce::Colour(0xffd5dde2),hubFace.getX(),hubFace.getY(),
     juce::Colour(0xff39444d),hubFace.getRight(),hubFace.getBottom(),false));
 g.fillEllipse(hubFace);
 g.setColour(juce::Colour(0x887f9aaa));
 g.drawEllipse(hubFace.reduced(1.0f),1.0f);

 // The value arc and raised pointer move; the supplied face artwork stays fixed.
 juce::Path valueArc;
 valueArc.addCentredArc(centre.x,centre.y,diameter*0.475f,diameter*0.475f,
                        0.0f,startAngle,angle,true);
 g.setColour(juce::Colour(0xff68d8f5).withAlpha(0.96f));
 g.strokePath(valueArc,juce::PathStrokeType(2.4f,juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
 juce::Path pointer;
 pointer.startNewSubPath(centre.x+std::cos(angle)*diameter*0.30f,
                         centre.y+std::sin(angle)*diameter*0.30f);
 pointer.lineTo(centre.x+std::cos(angle)*diameter*0.405f,
                centre.y+std::sin(angle)*diameter*0.405f);
 g.setColour(juce::Colour(0xffeafaff));
 g.strokePath(pointer,juce::PathStrokeType(3.2f,juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
}
void HuntericeRecordsM1AudioProcessorEditor::Dial::mouseDoubleClick(const juce::MouseEvent&){
 valueEditor.setText(juce::String(getValue(),3),juce::dontSendNotification);
 valueEditor.setBounds(getLocalBounds().withSizeKeepingCentre(76,24));
 valueEditor.setVisible(true);valueEditor.toFront(true);valueEditor.showEditor();
}

void HuntericeRecordsM1AudioProcessorEditor::Wave::paint(juce::Graphics&g){
 auto r=getLocalBounds().toFloat();
 // Recessed display housing: shadow, machined bezel and inner glass lip.
 g.setColour(juce::Colour(0xd9000000));
 g.fillRoundedRectangle(r.translated(0.0f,3.0f),8.0f);
 g.setGradientFill(juce::ColourGradient(
     juce::Colour(0xff82909b),r.getX(),r.getY(),
     juce::Colour(0xff10171e),r.getRight(),r.getBottom(),false));
 g.fillRoundedRectangle(r,8.0f);
 auto bezel=r.reduced(2.0f);
 g.setColour(juce::Colour(0xff03070a));g.drawRoundedRectangle(bezel,6.0f,1.2f);
 auto glass=bezel.reduced(2.0f);
 if(screenSkin.isValid())g.drawImageWithin(screenSkin,juce::roundToInt(glass.getX()),juce::roundToInt(glass.getY()),
     juce::roundToInt(glass.getWidth()),juce::roundToInt(glass.getHeight()),juce::RectanglePlacement::stretchToFit);
 else{g.setColour(juce::Colour(0xff080d14));g.fillRoundedRectangle(glass,4.0f);}
 g.setColour(juce::Colour(0x6678dfff));g.drawRoundedRectangle(glass.reduced(0.5f),4.0f,0.8f);
 auto display=glass.reduced(juce::jmax(7.0f,glass.getHeight()*0.055f));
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
  displayCleared=!displayCleared;
  repaint();
  return;
 }
 auto t=proc.getTrack(index);
 if(!t){if(onEmptyClick)onEmptyClick();return;}
 if(!e.mods.isLeftButtonDown()||getWidth()<=0)return;
 const double duration=static_cast<double>(t->audio.getNumSamples())/t->rate;
 const double target=juce::jlimit(0.0,duration,e.position.x/getWidth()*duration);
 const double playhead=proc.position(index);
 const float playheadX=static_cast<float>(playhead/duration)*getWidth();
 if(std::abs(e.position.x-playheadX)<=14.0f){
  displayCleared=false;
  scrubbing=true;lastScrubSeconds=playhead;lastScrubTimeMs=juce::Time::getMillisecondCounterHiRes();
  proc.beginScratch(index,playhead);
 }else{
  displayCleared=false;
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
 b(dButtonA,185,525,72,64);b(bpmA,267,530,76,52);b(downA,350,528,42,58);b(upA,398,528,42,58);b(mkA,448,525,70,64);
 b(dButtonB,842,525,72,64);b(bpmB,924,530,76,52);b(downB,1007,528,42,58);b(upB,1055,528,42,58);b(mkB,1105,525,70,64);
 b(mixA,188,610,96,96);b(panA,392,610,96,96);b(mixB,837,610,96,96);b(panB,1043,610,96,96);
 b(du,602,526,142,142);b(status,470,732,440,20);
 b(dPanel,430,155,516,420);b(stemPanel,438,190,500,360);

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
 if(!proc.getStemSet(deck)){statusText("No separated stems are loaded for this deck.");return;}
 stemDeck=deck;stemAttachments={};stemMuteAttachments={};stemSoloAttachments={};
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
 menu.addSeparator();
 menu.addItem(3,"Choose local htdemucs model folder...");
 menu.addItem(4,"Choose stems output folder...");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&du),[safe](int result){
  if(!safe)return;
  if(result==1)safe->runDU(0);
  else if(result==2)safe->runDU(1);
  else if(result==5)safe->showStemPanel(0);
  else if(result==6)safe->showStemPanel(1);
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
 if(!duModelDirectory.isDirectory()
    ||!duModelDirectory.getChildFile("955717e8-8726e21a.th").existsAsFile()){
  statusText("DU: choose a folder containing the local htdemucs checkpoint first.");
  return;
 }
 if(!duOutputDirectory.isDirectory()&&!duOutputDirectory.createDirectory()){
  statusText("DU: could not create the stems output folder.");
  return;
 }
 const auto sourceTrack=proc.getTrack(deck);
 const auto sourcePath=sourceTrack->path;
 const auto outputDirectory=duOutputDirectory;
 statusText("DU: separating Deck "+juce::String(deck==0?"A":"B")+" offline. The editor will stay open.");
 juce::Component::SafePointer<HuntericeRecordsM1AudioProcessorEditor> safe(this);
 proc.separateTrackAsync(deck,duModelDirectory,outputDirectory,[safe,deck,sourceTrack,sourcePath,outputDirectory](bool ok,juce::String message){
  if(!safe)return;
  if(!ok){safe->statusText("DU FAILED — "+message);return;}
  const auto currentTrack=safe->proc.getTrack(deck);
  if(!currentTrack||currentTrack!=sourceTrack){
   safe->statusText("DU COMPLETE — original stems saved, but the deck source changed; they were not loaded.");
   return;
  }
  const auto folder=outputDirectory.getChildFile(juce::File(sourcePath).getFileNameWithoutExtension());
  safe->statusText("DU COMPLETE — validating and loading four stems...");
  safe->proc.loadStemSetAsync(deck,folder,[safe,deck,sourceTrack,sourcePath,message](bool loaded,juce::String error){
   if(!safe)return;
   const auto latestTrack=safe->proc.getTrack(deck);
   if(!latestTrack||latestTrack!=sourceTrack){
    safe->statusText("DU STEM LOAD CANCELLED — deck source changed.");
    return;
   }
   if(loaded){safe->statusText("DU READY — "+message);safe->showStemPanel(deck);}
   else safe->statusText("DU STEM LOAD FAILED — "+error);
  });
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

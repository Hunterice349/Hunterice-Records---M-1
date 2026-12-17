#pragma once
#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"

class HuntericeRecordsM1AudioProcessorEditor final:public juce::AudioProcessorEditor,private juce::Timer{
public:
 explicit HuntericeRecordsM1AudioProcessorEditor(HuntericeRecordsM1AudioProcessor&);
 void paint(juce::Graphics&)override;
 void resized()override;
private:
 class AnimatedTextButton final:public juce::TextButton,private juce::Timer{
 public:
  using juce::TextButton::TextButton;
  void mouseDown(const juce::MouseEvent& e)override{
   juce::TextButton::mouseDown(e);targetDepth=1.0f;startTimerHz(60);
  }
  void mouseUp(const juce::MouseEvent& e)override{
   juce::TextButton::mouseUp(e);targetDepth=0.0f;startTimerHz(60);
  }
 private:
  void timerCallback()override{
   const float delta=targetDepth-pressDepth;
   pressDepth+=delta*0.36f;
   if(std::abs(delta)<0.012f){pressDepth=targetDepth;stopTimer();}
   getProperties().set("m1PressDepth",pressDepth);
   repaint();
  }
  float pressDepth=0.0f,targetDepth=0.0f;
 };
 class AnimatedImageButton final:public juce::ImageButton,private juce::Timer{
 public:
  void setDUChrome(bool enabled) noexcept{chromeDU=enabled;repaint();}
  void mouseDown(const juce::MouseEvent& e)override{
   juce::ImageButton::mouseDown(e);targetDepth=1.0f;startTimerHz(60);
  }
  void mouseUp(const juce::MouseEvent& e)override{
   juce::ImageButton::mouseUp(e);targetDepth=0.0f;startTimerHz(60);
  }
  void paintButton(juce::Graphics& g,bool highlighted,bool down)override{
   if(chromeDU){
    auto face=getLocalBounds().toFloat().reduced(3.0f);
    const float depth=pressDepth*2.2f;
    g.setColour(juce::Colour(0xe0000000));
    g.fillEllipse(face.translated(0.0f,depth+3.0f));
    auto shell=face.translated(0.0f,depth);
    g.setGradientFill(juce::ColourGradient(
        juce::Colour(0xfff0f2f3),shell.getX(),shell.getY(),
        juce::Colour(0xff15191d),shell.getRight(),shell.getBottom(),false));
    g.fillEllipse(shell);
    auto darkRim=shell.reduced(shell.getWidth()*0.055f);
    g.setColour(juce::Colour(0xff090b0d));
    g.drawEllipse(darkRim,juce::jmax(2.0f,shell.getWidth()*0.035f));
    auto metalFace=shell.reduced(shell.getWidth()*0.105f);
    g.setGradientFill(juce::ColourGradient(
        juce::Colour(0xffd5d7d8),metalFace.getX(),metalFace.getY(),
        juce::Colour(0xff686b6d),metalFace.getRight(),metalFace.getBottom(),false));
    g.fillEllipse(metalFace);
    g.setColour(juce::Colour(0x99ffffff));
    g.drawEllipse(metalFace.reduced(1.0f),1.0f);
    g.setColour(juce::Colour(0xff050505));
    g.setFont(juce::Font(juce::FontOptions(metalFace.getHeight()*0.34f,juce::Font::bold)));
    g.drawFittedText("DU",metalFace.toNearestInt(),juce::Justification::centred,1);
    if(highlighted){
     g.setColour(juce::Colour(0x337fe4ff));
     g.drawEllipse(shell.reduced(1.0f),2.0f);
    }
    return;
   }
   auto plate=getLocalBounds().toFloat().reduced(2.0f);
   const float depth=pressDepth*2.2f;
   g.setColour(juce::Colour(0xd8000000));
   g.fillRoundedRectangle(plate.translated(0.0f,depth+3.0f),juce::jmin(9.0f,plate.getHeight()*0.16f));
   auto shell=plate.translated(0.0f,depth);
   g.setGradientFill(juce::ColourGradient(
       juce::Colour(0xff87949e),shell.getX(),shell.getY(),
       juce::Colour(0xff111820),shell.getRight(),shell.getBottom(),false));
   g.fillRoundedRectangle(shell,juce::jmin(9.0f,shell.getHeight()*0.16f));
   g.setColour(juce::Colour(0xff03070b));
   g.drawRoundedRectangle(shell.reduced(0.8f),juce::jmin(8.0f,shell.getHeight()*0.15f),1.2f);
   auto inset=shell.reduced(2.2f);
   g.setColour(juce::Colour(0xff1a252e));
   g.drawRoundedRectangle(inset,juce::jmin(7.0f,inset.getHeight()*0.15f),0.8f);
   g.saveState();
   g.addTransform(juce::AffineTransform::translation(0.0f,depth));
   juce::ImageButton::paintButton(g,highlighted,down);
   g.restoreState();
  }
 private:
  void timerCallback()override{
   const float delta=targetDepth-pressDepth;
   pressDepth+=delta*0.36f;
   if(std::abs(delta)<0.012f){pressDepth=targetDepth;stopTimer();}
   repaint();
  }
  float pressDepth=0.0f,targetDepth=0.0f;
  bool chromeDU=false;
 };
 class Dial:public juce::Slider{
 public:
  explicit Dial(juce::Image skin,juce::Image atlas):skinImage(std::move(skin)),meshAtlas(std::move(atlas)){
   setSliderStyle(RotaryHorizontalVerticalDrag);setTextBoxStyle(NoTextBox,false,0,0);setRange(0,1,.001);
   // Standard 270-degree rotary travel: minimum left, maximum right.
   setRotaryParameters(-1.5f*juce::MathConstants<float>::halfPi,
                       1.5f*juce::MathConstants<float>::halfPi,true);
   valueEditor.setJustificationType(juce::Justification::centred);
   valueEditor.setColour(juce::Label::backgroundColourId,juce::Colour(0xee101820));
   valueEditor.setColour(juce::Label::textColourId,juce::Colours::white);
   valueEditor.setColour(juce::Label::outlineColourId,juce::Colour(0xff63c8eb));
   valueEditor.setEditable(false,true,false);
   valueEditor.onTextChange=[this]{auto t=valueEditor.getText().trim().replace(",",".");if(t.isNotEmpty())setValue(t.getDoubleValue(),juce::sendNotificationSync);};
   valueEditor.onEditorHide=[this]{valueEditor.setVisible(false);};
   addAndMakeVisible(valueEditor);valueEditor.setVisible(false);
   setTooltip("Turn to adjust; double-click to type an exact value");
  }
  void paint(juce::Graphics&)override;
  void mouseDoubleClick(const juce::MouseEvent&)override;
  void mouseDown(const juce::MouseEvent&)override;
  void mouseUp(const juce::MouseEvent&)override;
  void valueChanged()override;
  void setGestureCallbacks(std::function<void()> start,
                           std::function<void(double,double)> move,
                           std::function<void()> end){
   onGestureStart=std::move(start);onGestureMove=std::move(move);onGestureEnd=std::move(end);
  }
 private:
  juce::Image skinImage,meshAtlas;
  juce::Label valueEditor;
  std::function<void()> onGestureStart,onGestureEnd;
  std::function<void(double,double)> onGestureMove;
  bool gestureActive=false;
  double previousGestureValue=0.0,lastGestureTimeMs=0.0;
 };
 class BpmDisplay:public juce::Label{
 public:
  explicit BpmDisplay(juce::Image skin):screenSkin(std::move(skin)){
   setColour(juce::Label::backgroundColourId,juce::Colours::transparentBlack);
  }
  void paint(juce::Graphics&g)override{
   if(screenSkin.isValid())
    g.drawImageWithin(screenSkin,0,0,getWidth(),getHeight(),juce::RectanglePlacement::stretchToFit);
   juce::Label::paint(g);
  }
 private:
  juce::Image screenSkin;
 };
 class Wave:public juce::Component,public juce::FileDragAndDropTarget{
 public:
  Wave(HuntericeRecordsM1AudioProcessor&p,int i,juce::Image skin):proc(p),index(i),screenSkin(std::move(skin)){}
  void paint(juce::Graphics&)override;
  void mouseDown(const juce::MouseEvent&)override;
  void mouseDrag(const juce::MouseEvent&)override;
  void mouseUp(const juce::MouseEvent&)override;
  bool isInterestedInFileDrag(const juce::StringArray& files) override;
  void fileDragEnter(const juce::StringArray&,int,int) override;
  void fileDragExit(const juce::StringArray&) override;
  void filesDropped(const juce::StringArray&,int,int) override;
  void setOnEmptyClick(std::function<void()> cb){onEmptyClick=std::move(cb);}
  void setOnFileDrop(std::function<void(const juce::File&)> cb){onFileDrop=std::move(cb);}
 private:
  HuntericeRecordsM1AudioProcessor&proc;int index;bool dragHover=false,scrubbing=false,displayCleared=false;
  double lastScrubSeconds=0.0,lastScrubTimeMs=0.0;
  std::function<void()>onEmptyClick;
  std::function<void(const juce::File&)>onFileDrop;
  juce::Image screenSkin;
 };
 class RackPanel:public juce::Component{
 public:void paint(juce::Graphics&)override;
 };
 void timerCallback()override;
 void choose(int);
 void loadDroppedFile(int,const juce::File&);
 void statusText(juce::String);
 void showDPanel(int);
 void bindDPanel(int);
 void hideDPanel();
 void showDUMenu();
 void chooseDUFolder(bool chooseModelFolder);
 void runDU(int deck);
 void showStemPanel(int deck);
 void hideStemPanel();
 void exportStemFiles();
 void dragExportedStem(int);

 HuntericeRecordsM1AudioProcessor&proc;
 juce::Image chassis,duArt,dArt,mkArt,arrowLeftArt,arrowRightArt;
 Dial color,scratch,mixA,panA,mixB,panB;
 Wave waveA,waveB;
 class M1ButtonLookAndFeel final:public juce::LookAndFeel_V4{
 public:
  void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;
 };
 M1ButtonLookAndFeel buttonLookAndFeel;
 AnimatedImageButton dButtonA,dButtonB,downA,upA,downB,upB,mkA,mkB;
 AnimatedImageButton du;
 juce::ToggleButton loopA{"LOOP A"},loopB{"LOOP B"};
 BpmDisplay bpmA,bpmB;
 juce::Label status;
 RackPanel dPanel,stemPanel;
 juce::Label stemTitle;
 AnimatedTextButton stemClose{"×"};
 juce::TextButton stemExportButton{"EXPORT PROCESSED STEMS"};
 std::array<juce::TextButton,6> stemDragButtons;
 std::array<juce::File,6> exportedStemFiles;
 std::array<juce::Slider,4> stemSliders;
 std::array<juce::Label,4> stemLabels;
 std::array<juce::ToggleButton,4> stemMuteButtons,stemSoloButtons;
 std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,4> stemAttachments;
 std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,4> stemMuteAttachments,stemSoloAttachments;
 int stemDeck=0;
 juce::Label dTitle;
 juce::ToggleButton dEnableToggle{"PROCESSING ON"},dAutoToggle{"AUTO MODE"};
 AnimatedTextButton dClose{"×"};
 std::array<juce::Slider,7>dSliders;
 std::array<juce::Label,7>dLabels;
 std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,7>dAttachments;
 std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>dEnableAttachment,dAutoAttachment;
 std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach[6];
 std::unique_ptr<juce::FileChooser> chooser;
 std::unique_ptr<juce::FileChooser> duChooser;
 juce::File duModelDirectory,duOutputDirectory;
 juce::String duModelName{"htdemucs"};
 int selectedDeck=0;
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HuntericeRecordsM1AudioProcessorEditor)
};

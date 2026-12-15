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
 class Dial:public juce::Slider{
 public:
  explicit Dial(juce::Image i):image(std::move(i)){
   setSliderStyle(RotaryHorizontalVerticalDrag);setTextBoxStyle(NoTextBox,false,0,0);setRange(0,1,.001);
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
 private:
  juce::Image image;
  juce::Label valueEditor;
 };
 class Wave:public juce::Component{
 public:
  Wave(HuntericeRecordsM1AudioProcessor&p,int i):proc(p),index(i){}
  void paint(juce::Graphics&)override;
  void mouseDown(const juce::MouseEvent&)override;
  void setOnEmptyClick(std::function<void()> cb){onEmptyClick=std::move(cb);}
 private:
  HuntericeRecordsM1AudioProcessor&proc;int index;std::function<void()>onEmptyClick;
 };
 class RackPanel:public juce::Component{
 public:void paint(juce::Graphics&)override;
 };
 void timerCallback()override;
 void choose(int);
 void statusText(juce::String);
 void showDPanel(int);
 void bindDPanel(int);
 void hideDPanel();

 HuntericeRecordsM1AudioProcessor&proc;
 juce::Image chassis,duArt;
 Dial color,scratch,mixA,panA,mixB,panB;
 Wave waveA,waveB;
 juce::TextButton dButtonA{"D"},dButtonB{"D"},downA{"◀"},upA{"▶"},downB{"◀"},upB{"▶"},mkA{"MK"},mkB{"MK"};
 juce::ImageButton du;
 juce::Label bpmA,bpmB,status;
 RackPanel dPanel;
 juce::Label dTitle;
 juce::ToggleButton dEnableToggle{"PROCESSING ON"},dAutoToggle{"AUTO MODE"};
 juce::TextButton dClose{"×"};
 std::array<juce::Slider,7>dSliders;
 std::array<juce::Label,7>dLabels;
 std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,7>dAttachments;
 std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>dEnableAttachment,dAutoAttachment;
 std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach[6];
 std::unique_ptr<juce::FileChooser> chooser;
 int selectedDeck=0;
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HuntericeRecordsM1AudioProcessorEditor)
};

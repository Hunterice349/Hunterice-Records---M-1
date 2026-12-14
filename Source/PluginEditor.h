#pragma once
#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"
class HuntericeRecordsM1AudioProcessorEditor final:public juce::AudioProcessorEditor,private juce::Timer{
public:explicit HuntericeRecordsM1AudioProcessorEditor(HuntericeRecordsM1AudioProcessor&);void paint(juce::Graphics&)override;void resized()override;
private:
 class Dial:public juce::Slider{public:explicit Dial(juce::Image i):image(std::move(i)){setSliderStyle(RotaryHorizontalVerticalDrag);setTextBoxStyle(NoTextBox,false,0,0);setRange(0,1,.001);}void paint(juce::Graphics&)override;private:juce::Image image;};
 class Wave:public juce::Component{public:Wave(HuntericeRecordsM1AudioProcessor&p,int i):proc(p),index(i){}void paint(juce::Graphics&)override;void mouseDown(const juce::MouseEvent&)override;std::function<void()> onEmptyClick;private:HuntericeRecordsM1AudioProcessor&proc;int index;};
 void timerCallback()override;void choose(int);void statusText(juce::String);
 HuntericeRecordsM1AudioProcessor&proc;juce::Image chassis,duArt;Dial color,scratch,mixA,panA,mixB,panB;Wave waveA,waveB;
 juce::TextButton loadA{"D"},loadB{"D"},downA{"◀"},upA{"▶"},downB{"◀"},upB{"▶"},mkA{"MK"},mkB{"MK"},sync{"SYNC"};juce::ImageButton du;juce::Label bpmA,bpmB,status;
 std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach[6];std::unique_ptr<juce::FileChooser> chooser;
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HuntericeRecordsM1AudioProcessorEditor)
};
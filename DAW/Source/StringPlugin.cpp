#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <vector>
#include "Suite.h"
using namespace juce;
namespace kks {
#include "Strings.h"
class CrownInstrument final : public AudioProcessor {
 public:
 static constexpr bool bass=CROWN_BASS;
 std::array<std::atomic<int>,13> settings{};
 void setPerformance(const Performance& x){for(int i=0;i<13;i++)settings[i]=x.values[i];}
 Performance performance()const{Performance x;for(int i=0;i<13;i++)x.values[i]=settings[i].load();return x;}
 MidiKeyboardState keyboard;
 std::array<std::atomic<int>,8> lit{};
 std::atomic<int> pendingRow{-1};
 Strings voices{bass?-4:-3};
 AudioProcessorValueTreeState params;
 static AudioProcessorValueTreeState::ParameterLayout controls(){
   AudioProcessorValueTreeState::ParameterLayout l;
   auto slider=[&](String key,String name,float min,float max,float initial){l.add(std::make_unique<AudioParameterFloat>(ParameterID{key,1},name,NormalisableRange<float>(min,max,.1f),initial));};
   auto choice=[&](String key,String name,StringArray items){l.add(std::make_unique<AudioParameterChoice>(ParameterID{key,1},name,items,0));};
   choice("voice","Technique",{"Automatic","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead","Soft","Tremolo","Slide","Hammer-on","Pull-off","Vibrato","Harmonic","Down","Up","Gallop","Chug","Scrape","Fret noise"});
   choice("tone","Tone",{"Direct DI","Glass clean","Valve crunch","Heavy drive","Bass grit"});
   choice("pick","Picking",{"Alternate","Down","Up"});
   if(!bass)choice("pair","Tracking",{"Single","Double"});
   slider("level","Output dB",-60,6,-12);slider("release","Release ms",5,1500,240);slider("vel","Velocity %",0,100,90);
   if(bass)choice("attackStyle","Attack",{"Picked","Finger (model)"});
   choice("reach","Fret spread",{"Unrestricted","3 frets","4 frets","5 frets","6 frets"});
   choice("response","Velocity",{"Soft","Linear","Hard"});
   choice("motion","Pick movement",{"Follow picking","Economy"});
   choice("stringCount","Strings",bass?StringArray{"4","5","6"}:StringArray{"6","7","8"});
   if(bass)l.add(std::make_unique<AudioParameterBool>(ParameterID{"slapPicking",1},"Slap picking",false));
   return l;
 }
 CrownInstrument():AudioProcessor(BusesProperties().withOutput("Main",AudioChannelSet::stereo(),true)),params(*this,nullptr,"CrownPerformance",controls()){setPerformance({});}
 const String getName()const override{return JucePlugin_Name;}
 bool acceptsMidi()const override{return true;}
 bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{return l.getMainOutputChannelSet()==AudioChannelSet::stereo()&&l.getMainInputChannelSet().isDisabled();}
 double getTailLengthSeconds()const override{return 1.5;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return "Crown";}
 void changeProgramName(int,const String&)override{}
 void prepareToPlay(double,int)override{voices.panic();}
 void releaseResources()override{voices.panic();}
 void reset()override{voices.panic();}
 float value(const char* key){return params.getRawParameterValue(key)->load();}
 void processBlock(AudioBuffer<float>& out,MidiBuffer& midi)override{
   ScopedNoDenormals guard;out.clear();if(out.getNumChannels()!=2)return;
   keyboard.processNextMidiBuffer(midi,0,out.getNumSamples(),true);
   bool dual=!bass&&value("pair")>.5f;
   if(voices.doubled!=dual){voices.panic();voices.doubled=dual;}
   if(bass)voices.attackStyle=value("slapPicking")>.5f?3:1+int(value("attackStyle"));
   voices.perf=performance();voices.artDefault=int(value("voice"));voices.pickMode=value("motion")>.5f?3:int(value("pick"));
   int reach=int(value("reach"));voices.fretSpan=reach?reach+2:0;
   voices.velocityCurve=int(value("response"));voices.rows=(bass?4:6)+int(value("stringCount"));
   if(auto* ph=getPlayHead())if(auto pos=ph->getPosition())if(auto tempo=pos->getBpm())voices.bpm=*tempo;
   voices.tone=int(value("tone"));
   double cfg[]={0,0,2,1400,85,value("release")};int at=0;
   float gain=Decibels::decibelsToGain(value("level"));double sensitivity=value("vel")*.01;
   auto render=[&](int end){while(at<end){
      float block[256];int n=jmin(128,end-at);
      voices.render(block,n,getSampleRate(),cfg,0);
      for(int c=0;c<2;c++)out.addFrom(c,at,block+c*n,n,gain);
      at+=n;
   }};
   for(auto e:midi){render(jlimit(0,out.getNumSamples(),e.samplePosition));auto msg=e.getMessage();
     if(msg.isNoteOn()){int hint=pendingRow.exchange(-1);if(hint>=0){voices.hint=hint;voices.hintNote=msg.getNoteNumber();}}
     voices.event(msg,24,sensitivity);}
   render(out.getNumSamples());midi.clear();
   int active[8]{};
   for(auto& v:voices.voices)if(v.region&&!v.released&&v.age>=0&&isPositiveAndBelow(v.row,8))active[v.row]=Luthier::light(voices,v);
   for(int i=0;i<8;i++)lit[i].store(active[i],std::memory_order_relaxed);
 }
 void getStateInformation(MemoryBlock& data)override{if(auto t=params.copyState().createXml()){performance().save(*t);copyXmlToBinary(*t,data);}}
 void setStateInformation(const void* data,int bytes)override{if(auto t=getXmlFromBinary(data,bytes))if(t->hasTagName("CrownPerformance")){Performance x;x.read(*t);setPerformance(x);params.replaceState(ValueTree::fromXml(*t));}}
 bool hasEditor()const override{return true;}
 struct Panel final:AudioProcessorEditor,private Timer {
   Suite::Style finish;
   CrownStage stage;
   ComboBox appearance;
   int appearanceTick=0,appearanceIndex=-1;
   String appearanceName(){return bass?"CrownBass":"CrownGuitar";}
   void updateAppearance(){
     int t=KksTheme::resolve(Suite::pref(appearanceName()),Suite::read("KingKStudio DAW",0),0);
     if(t!=appearanceIndex){
       appearanceIndex=t;finish.theme(t);
       for(auto& label:labels)label.setColour(Label::textColourId,finish.shade(Colour(0xffe6d9c5)));
       for(auto& dial:controls)dial.setColour(Slider::rotarySliderFillColourId,t>=6?finish.accent:Colour(0xffefba62));
       sendLookAndFeelChange();repaint();
     }
   }
   TooltipWindow tips{this,400};
   void timerCallback()override{
     if(++appearanceTick>=6){appearanceTick=0;updateAppearance();}
     if(bass&&choice[2].getNumItems()){
       int selected=p.value("slapPicking")>.5f?4:1+int(p.value("pick"));
       choice[2].setSelectedId(selected,dontSendNotification);
     }
     stage.sync(bass,(bass?4:6)+int(p.value("stringCount")),0,p.performance());stage.repaint();
   }
   ~Panel()override{stopTimer();stage.stop();setLookAndFeel(nullptr);}
   TextButton edit{"Tuning / Performance"};CrownInstrument& p;ComboBox choice[8];Slider controls[3];Label labels[11];
   std::vector<std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>> ca;
   std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>> sa;
   Panel(CrownInstrument& owner):AudioProcessorEditor(owner),p(owner){
     finish.theme(0);setLookAndFeel(&finish);addAndMakeVisible(stage);
     addAndMakeVisible(appearance);KksTheme::bind(appearance,Suite::pref(appearanceName()),0,[this]{updateAppearance();});
     updateAppearance();
     stage.change=[this](int rows,Performance config){
       auto* param=p.params.getParameter("stringCount");
       param->beginChangeGesture();param->setValueNotifyingHost(param->convertTo0to1(float(rows-(bass?4:6))));param->endChangeGesture();
       p.setPerformance(config);p.updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));timerCallback();
     };
     stage.trigger=[this](int k,int row,bool on){if(on){p.pendingRow=row;p.keyboard.noteOn(1,k,.82f);}else p.keyboard.noteOff(1,k,0);};
     stage.read=[this](std::array<int,8>& a){for(int i=0;i<8;i++)a[i]=p.lit[i].load();};
     timerCallback();startTimerHz(24);
     addAndMakeVisible(edit);
     edit.onClick=[this]{p.performance().edit((bass?4:6)+int(p.value("stringCount")),[s=Component::SafePointer<Panel>(this)](Performance x){if(s){s->p.setPerformance(x);s->p.updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));}});};
     int menus=0;
     for(auto* param:p.getParameters()){
       auto id=dynamic_cast<AudioProcessorParameterWithID*>(param)->paramID;
       if(id=="slapPicking")continue;
       int i=dynamic_cast<AudioParameterChoice*>(param)?menus++:8+int(sa.size());
       auto& label=labels[i];label.setFont(finish.font(14.f).withExtraKerningFactor(.035f));label.setColour(Label::textColourId,finish.shade(Colour(0xffe6d9c5)));label.setText(param->getName(32),dontSendNotification);label.setJustificationType(Justification::centred);addAndMakeVisible(label);
       if(auto* menu=dynamic_cast<AudioParameterChoice*>(param)){
         auto& box=choice[i];box.addItemList(menu->choices,1);addAndMakeVisible(box);
         if(bass&&id=="pick"){
           box.addItem("Slap",4);
           box.onChange=[this]{
             int selected=choice[2].getSelectedId();if(selected<1)return;
             auto set=[this](const char* key,float v){auto* q=p.params.getParameter(key);q->beginChangeGesture();q->setValueNotifyingHost(q->convertTo0to1(v));q->endChangeGesture();};
             if(selected!=4)set("pick",float(selected-1));
             set("slapPicking",selected==4?1.f:0.f);
           };
         }else ca.push_back(std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.params,id,box));
       }else{
         auto& dial=controls[sa.size()];dial.getProperties().set("crownStage",true);dial.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);dial.setTextBoxStyle(Slider::TextBoxBelow,false,92,22);
         dial.setColour(Slider::rotarySliderFillColourId,appearanceIndex>=6?finish.accent:Colour(0xffefba62));addAndMakeVisible(dial);
         sa.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.params,id,dial));
       }
     }
     setResizable(true,true);setResizeLimits(750,518,1580,990);setSize(948,630);
   }
   void resized()override{
     int w=getWidth(),h=getHeight(),menus=4;
     stage.space=jlimit(174,244,h/3);stage.setBounds(0,55,w,h-55);
     int top=55+stage.bottom()-stage.space;edit.setBounds(w-185,12,170,30);
     appearance.setBounds(w-339,12,145,30);
     for(int i=0;i<7;i++){
       int width=w/(i<4?menus:3),x=i%4*width,y=top+i/4*44;
       labels[i].setBounds(x,y,width,18);choice[i].setBounds(x+8,y+18,width-16,26);
     }
     labels[7].setVisible(false);choice[7].setVisible(false);
     for(int i=0;i<3;i++){labels[i+8].setBounds(i*w/3,top+89,w/3,18);controls[i].setBounds(i*w/3,top+107,w/3,stage.space-109);}
   }
   void paint(Graphics& g)override{
     g.setGradientFill(ColourGradient(finish.shade(Colour(0xff303037)),0,0,finish.shade(Colour(0xff101115)),0,float(getHeight()),false));g.fillAll();
     g.setColour(appearanceIndex>=6?finish.textInk(finish.accent):Colour(0xffefba62));g.setFont(finish.font(23.f,true));g.drawText(bass?"CROWN BASS":"CROWN GUITAR",18,7,getWidth()-36,45,Justification::centredLeft);
     g.drawHorizontalLine(54,14,getWidth()-14);g.setFont(14.f);
     g.setFont(finish.font(14.f));
     g.drawFittedText(p.voices.bank.regions.empty()?"Missing Strings library":"Piano Roll  /  Playlist",215,14,jmax(0,getWidth()-562),26,Justification::centred,1);
   }
 };
 AudioProcessorEditor* createEditor()override{return new Panel(*this);}
};
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new kks::CrownInstrument;}

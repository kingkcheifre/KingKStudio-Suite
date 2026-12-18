#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <vector>
#include "StringTuning.h"
using namespace juce;
namespace kks {
#include "Strings.h"
class CrownInstrument final : public AudioProcessor {
 public:
 static constexpr bool bass=CROWN_BASS;
 Strings voices{bass?-4:-3};
 AudioProcessorValueTreeState params;
 std::array<std::atomic<float>*,8> customValues{};
 static AudioProcessorValueTreeState::ParameterLayout controls(){
   AudioProcessorValueTreeState::ParameterLayout l;
   auto slider=[&](String key,String name,float min,float max,float initial){l.add(std::make_unique<AudioParameterFloat>(ParameterID{key,1},name,NormalisableRange<float>(min,max,.1f),initial));};
   auto choice=[&](String key,String name,StringArray items){l.add(std::make_unique<AudioParameterChoice>(ParameterID{key,1},name,items,0));};
   choice("voice","Technique",{"Automatic","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead","Soft","Tremolo","Slide","Hammer-on","Pull-off","Vibrato","Harmonic","Down","Up"});
   choice("tone","Tone",{"Direct DI","Glass clean","Valve crunch","Heavy drive","Bass grit"});
   choice("pick","Picking",{"Alternate","Down","Up"});
   if(!bass)choice("pair","Tracking",{"Single","Double"});
   slider("level","Output dB",-60,6,-12);slider("release","Release ms",5,1500,240);slider("vel","Velocity %",0,100,90);
   if(bass)choice("attackStyle","Attack",{"Picked","Finger (model)"});
   choice("reach","Fret spread",{"Unrestricted","3 frets","4 frets","5 frets","6 frets"});
   choice("response","Velocity",{"Soft","Linear","Hard"});
   choice("motion","Pick movement",{"Follow picking","Economy"});
   choice("stringCount","Strings",bass?StringArray{"4","5"}:StringArray{"6","7","8"});
   if(bass)choice("bassStrings","Strings",{"Legacy 4/5","4","5","6"});
   StringArray tunings;for(int t=0;t<=crown_tuning::custom;++t)tunings.add(String(crown_tuning::presetName(t)));
   choice("tuning","Tuning",tunings);
   auto initial=crown_tuning::native(bass,bass?4:6);
   for(int i=0;i<8;++i)l.add(std::make_unique<AudioParameterInt>(ParameterID{"customPitch"+String(i),1},"Custom open pitch "+String(i+1),0,127,initial[i]));
   return l;
 }
 CrownInstrument():AudioProcessor(BusesProperties().withOutput("Main",AudioChannelSet::stereo(),true)),params(*this,nullptr,"CrownPerformance",controls()){
   for(int i=0;i<8;++i)customValues[i]=params.getRawParameterValue("customPitch"+String(i));
 }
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
 int rows(){
   int extra=int(value("stringCount"));
   if(bass){int selection=int(value("bassStrings"));if(selection)extra=selection-1;}
   return crown_tuning::stringCount(bass,extra);
 }
 void processBlock(AudioBuffer<float>& out,MidiBuffer& midi)override{
   ScopedNoDenormals guard;out.clear();if(out.getNumChannels()!=2)return;
   bool dual=!bass&&value("pair")>.5f;
   if(voices.doubled!=dual){voices.panic();voices.doubled=dual;}
   if(bass)voices.attackStyle=1+int(value("attackStyle"));
   voices.artDefault=int(value("voice"));voices.pickMode=value("motion")>.5f?3:int(value("pick"));
   int reach=int(value("reach"));voices.fretSpan=reach?reach+2:0;
   voices.velocityCurve=int(value("response"));crown_tuning::Pitches custom{};
   int mode=int(value("tuning")),rows=this->rows();
   if(mode==crown_tuning::custom)for(int i=0;i<8;++i)custom[i]=int(customValues[i]->load());
   voices.configure(rows,0,mode,custom);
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
   for(auto e:midi){render(jlimit(0,out.getNumSamples(),e.samplePosition));voices.event(e.getMessage(),24,sensitivity);}
   render(out.getNumSamples());midi.clear();
 }
 void getStateInformation(MemoryBlock& data)override{if(auto t=params.copyState().createXml())copyXmlToBinary(*t,data);}
 void setStateInformation(const void* data,int bytes)override{if(auto t=getXmlFromBinary(data,bytes))if(t->hasTagName("CrownPerformance"))params.replaceState(ValueTree::fromXml(*t));}
 bool hasEditor()const override{return true;}
 struct Panel final:AudioProcessorEditor, private Timer {
   CrownInstrument& p;ComboBox choice[9];Slider controls[3];Label labels[12];TextButton customButton{"Edit custom tuning"};
   std::vector<std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>> ca;
   std::vector<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>> sa;
   Panel(CrownInstrument& owner):AudioProcessorEditor(owner),p(owner){
     for(auto* param:p.getParameters()){
       auto id=dynamic_cast<AudioProcessorParameterWithID*>(param)->paramID;
       if(id.startsWith("customPitch")||(bass&&id=="stringCount"))continue;
       int i=dynamic_cast<AudioParameterChoice*>(param)?int(ca.size()):9+int(sa.size());
       auto& label=labels[i];label.setText(param->getName(32),dontSendNotification);label.setJustificationType(Justification::centred);addAndMakeVisible(label);
       if(auto* menu=dynamic_cast<AudioParameterChoice*>(param)){
         auto& box=choice[i];box.addItemList(menu->choices,1);addAndMakeVisible(box);
         ca.push_back(std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.params,id,box));
       }else{
         auto& dial=controls[sa.size()];dial.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);dial.setTextBoxStyle(Slider::TextBoxBelow,false,92,22);
         dial.setColour(Slider::rotarySliderFillColourId,Colour(0xffefba62));addAndMakeVisible(dial);
         sa.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.params,id,dial));
       }
     }
     choice[8].setTooltip("Unavailable presets fall back to the native standard for the selected string count. Use Edit custom tuning for per-string notes.");
     addAndMakeVisible(customButton);customButton.onClick=[this]{
       int n=p.rows();
       int mode=int(p.value("tuning"));crown_tuning::Pitches notes{};
       for(int i=0;i<8;++i)notes[i]=int(p.value(("customPitch"+String(i)).toRawUTF8()));
       auto current=crown_tuning::resolve(bass,n,mode,notes,0);
       auto* w=new AlertWindow("Custom tuning","Enter one note per string, from lowest to highest, with octave numbers.",MessageBoxIconType::NoIcon);
       w->addTextEditor("notes",String(crown_tuning::format(current,n)),"Open-string notes");
       w->addButton("Apply",1);w->addButton("Cancel",0);
       w->enterModalState(true,ModalCallbackFunction::create([w,n,s=Component::SafePointer<Panel>(this)](int ok){
         if(!ok||!s)return;
         crown_tuning::Pitches pitches{};
         if(n!=s->p.rows()||!crown_tuning::parse(w->getTextEditorContents("notes").toStdString(),bass,n,pitches)){
           AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Invalid tuning","Check string count and ascending open notes. Current settings were kept.");return;
         }
         auto set=[&](String id,int v){if(auto* parameter=s->p.params.getParameter(id)){parameter->beginChangeGesture();parameter->setValueNotifyingHost(parameter->convertTo0to1(float(v)));parameter->endChangeGesture();}};
         for(int i=0;i<8;++i)set("customPitch"+String(i),pitches[i]);
         set("tuning",crown_tuning::custom);
       }),true);
     };
     setResizable(true,true);setResizeLimits(560,400,1280,780);setSize(660,440);startTimerHz(5);
   }
   void timerCallback()override{
     int n=p.rows();
     for(int t=1;t<crown_tuning::custom;++t)choice[8].setItemEnabled(t+1,crown_tuning::presetAvailable(bass,n,t));
     crown_tuning::Pitches notes{};for(int i=0;i<8;++i)notes[i]=int(p.customValues[i]->load());
     int mode=int(p.value("tuning"));
     choice[8].setTooltip("Effective tuning: "+String(crown_tuning::format(crown_tuning::resolve(bass,n,mode,notes,0),n))+" (unavailable choices use native standard).");
   }
   ~Panel()override{stopTimer();}
   void resized()override{
     int w=getWidth(),h=getHeight(),menus=4;
     for(int i=0;i<9;i++){int x=i%4*w/menus,y=62+i/4*60;labels[i].setBounds(x,y,w/menus,22);choice[i].setBounds(x+8,y+23,w/menus-16,30);}
     customButton.setBounds(w/4+8,205,w/4-16,30);
     for(int i=0;i<3;i++){labels[i+9].setBounds(i*w/3,248,w/3,22);controls[i].setBounds(i*w/3,273,w/3,h-312);}
   }
   void paint(Graphics& g)override{
     g.setGradientFill(ColourGradient(Colour(0xff303037),0,0,Colour(0xff101115),0,float(getHeight()),false));g.fillAll();
     g.setColour(Colour(0xffefba62));g.setFont(23.f);g.drawText(p.getName(),18,7,getWidth()-36,45,Justification::centredLeft);
     g.drawHorizontalLine(54,14,getWidth()-14);g.setFont(14.f);
     g.drawText(p.voices.bank.regions.empty()?"Missing Strings library • restore the review bundle":"Low notes take priority in new tunings • use CC117–119 for techniques / pick",0,getHeight()-34,getWidth(),26,Justification::centred);
   }
 };
 AudioProcessorEditor* createEditor()override{return new Panel(*this);}
};
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new kks::CrownInstrument;}


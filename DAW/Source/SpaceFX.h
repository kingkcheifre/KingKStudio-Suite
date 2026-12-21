#pragma once
#include "Suite.h"
namespace kks {
using namespace juce;
// One zero-latency processor for built-in slots and the two VST3 wrappers.
// Adapted from KingKVox Echo and Space. No dependency on the vocal processor.
struct SpaceFX final : AudioPluginInstance {
  const bool delay;
  enum {TimeMs,Depth,Shape,Tone,Low,High,Mix,Level,Bypass,Mode,Sync,Division,Count};
  std::array<RangedAudioParameter*,Count> params{};
  std::array<SmoothedValue<float>,Count> smooth;
  AudioBuffer<float> line;
  Reverb verb;
  double rate=44100;
  float lp[2]{},dc[2]{};
  int head=0,valid=0,quiet=0;
  bool awake=false;
  int program=0;
  std::array<std::atomic<float>,256> trace{};std::atomic<int> traceHead{0};
  explicit SpaceFX(bool echo):AudioPluginInstance(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
    .withOutput("Output",AudioChannelSet::stereo(),true)),delay(echo){
    auto add=[&](int i,RangedAudioParameter* p){params[i]=p;addHostedParameter(std::unique_ptr<HostedParameter>(p));};
    auto dial=[&](int i,String id,String name,float min,float max,float initial,String units,float skew=1.f){
      add(i,new AudioParameterFloat(ParameterID{id,1},name,NormalisableRange<float>(min,max,.01f,skew),initial,
        AudioParameterFloatAttributes().withLabel(units)));
    };
    dial(TimeMs,"time",echo?"Delay":"Pre-delay",echo?1.f:0.f,echo?3000.f:250.f,echo?325.f:22.f," ms",.55f);
    dial(Depth,"depth",echo?"Feedback":"Decay",echo?0.f:.3f,echo?94.f:10.f,echo?34.f:2.4f,echo?" %":" s");
    dial(Shape,"space",echo?"Spread":"Room size",0,100,echo?0.f:58.f," %");
    dial(Tone,"tone",echo?"Tape drive":"Damping",0,100,38," %");
    dial(Low,"low","Low cut",15,1600,90," Hz",.48f);
    dial(High,"high","High cut",1800,20000,9500," Hz",.6f);
    dial(Mix,"mix","Mix",0,100,28," %");
    dial(Level,"level","Output",-36,12,0," dB");
    add(Bypass,new AudioParameterBool(ParameterID{"bypass",1},"Bypass",false));
    add(Mode,new AudioParameterChoice(ParameterID{"mode",1},"Style",echo?StringArray{"Stereo","Ping-pong","Tape"}:StringArray{"Room","Hall","Plate"},0));
    if(echo){
      add(Sync,new AudioParameterBool(ParameterID{"sync",1},"Tempo sync",false));
      add(Division,new AudioParameterChoice(ParameterID{"division",1},"Division",
        {"1/32","1/32 D","1/32 T","1/16","1/16 D","1/16 T","1/8","1/8 D","1/8 T","1/4","1/4 D","1/4 T","1/2","1/2 D","1/2 T"},6));
    }
  }
  float value(int i)const{return params[i]->convertFrom0to1(params[i]->getValue());}
  const String getName()const override{return delay?"Crown Delay":"Crown Reverb";}
  void fillInPluginDescription(PluginDescription& d)const override{
    d.name=d.descriptiveName=getName();d.pluginFormatName=d.manufacturerName="KingKStudio";
    d.fileOrIdentifier="native:"+d.name;d.uniqueId=delay?0x43643036:0x43723036;
    d.numInputChannels=d.numOutputChannels=2;d.isInstrument=false;d.category="Effect";
  }
  static PluginDescription describe(bool echo){PluginDescription d;SpaceFX(echo).fillInPluginDescription(d);return d;}
  static bool matches(const PluginDescription& d){
    return d.pluginFormatName=="KingKStudio"&&(d.name=="Crown Delay"||d.name=="Crown Reverb");
  }
  bool isBusesLayoutSupported(const BusesLayout& l)const override{
    auto s=l.getMainOutputChannelSet();return s==l.getMainInputChannelSet()&&(s==AudioChannelSet::mono()||s==AudioChannelSet::stereo());
  }
  void prepareToPlay(double sr,int)override{
    rate=sr;line.setSize(2,int(sr*(delay?10.0:.3))+4);line.clear();
    if(!delay)verb.setSampleRate(sr);
    for(auto& s:smooth)s.reset(sr,.025);
    reset();
  }
  void reset()override{
    awake=false;head=valid=quiet=0;lp[0]=lp[1]=dc[0]=dc[1]=0;
    if(!delay)verb.reset();
  }
  void releaseResources()override{reset();}
  double getTailLengthSeconds()const override{
    if(!delay)return 18.;
    return 10.*(1+std::ceil(std::log(1.e-7)/std::log(jmax(.001,double(value(Depth))*.01))));
  }
  float tap(int c,float distance)const{
    int k=int(distance);if(k>valid)return 0;
    int a=head-k;if(a<0)a+=line.getNumSamples();
    float v=line.getSample(c,a),w=k==valid?0:line.getSample(c,a?a-1:line.getNumSamples()-1);
    return v+(w-v)*(distance-k);
  }
  float milliseconds()const{
    if(!delay||value(Sync)<.5f)return value(TimeMs);
    double bpm=120;
    if(auto* h=getPlayHead())if(auto p=h->getPosition())if(auto b=p->getBpm())if(*b>0)bpm=*b;
    int d=int(value(Division));
    return float(60000./bpm*(1<<(d/3))*.125*(d%3==1?1.5:d%3==2?2./3:1.));
  }
  void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{
    ScopedNoDenormals guard;
    int n=b.getNumSamples(),ch=jmin(2,b.getNumChannels());
    if(!n||!ch||!line.getNumSamples())return;
    if(!awake&&b.getMagnitude(0,n)==0)return;
    auto target=[&](int i,float v){if(!awake)smooth[i].setCurrentAndTargetValue(v);else smooth[i].setTargetValue(v);};
    float ms=milliseconds();
    target(TimeMs,jlimit(delay?1.f:0.f,float(line.getNumSamples()-2),float(ms*rate*.001)));
    target(Depth,value(Depth));target(Shape,value(Shape)*.01f);target(Tone,value(Tone)*.01f);
    for(int i:{Low,High})target(i,float(1-std::exp(-6.2831853*jmin(double(value(i)),rate*.47)/rate)));
    target(Mix,value(Mix)*.01f);target(Level,Decibels::decibelsToGain(value(Level)));target(Bypass,value(Bypass));
    int style=int(value(Mode));
    target(Mode,delay&&style==1&&ch==2?1.f:0.f);
    target(Sync,delay&&style==2?1.f:0.f);
    // Keep a full delay period on either side of a time ramp, including sparse echoes.
    int hold=delay?int(jmax(smooth[TimeMs].getCurrentValue(),smooth[TimeMs].getTargetValue())+.1*rate):int(.55*rate);
    awake=true;
    for(int i=0;i<n;++i){
      float time=smooth[TimeMs].getNextValue(),depth=smooth[Depth].getNextValue();
      float size=smooth[Shape].getNextValue(),tone=smooth[Tone].getNextValue();
      float lo=smooth[Low].getNextValue(),hi=smooth[High].getNextValue();
      float mix=smooth[Mix].getNextValue(),gain=smooth[Level].getNextValue(),off=smooth[Bypass].getNextValue();
      float ping=smooth[Mode].getNextValue(),tape=smooth[Sync].getNextValue();
      float dry[]={b.getSample(0,i),b.getSample(ch-1,i)},wet[2]{};
      bool energy=false;
      if(!delay&&!(i%32)){
        Reverb::Parameters p;
        // Map nominal decay to JUCE comb feedback (average comb period ~31 ms).
        p.roomSize=jlimit(0.f,1.f,(std::pow(.001f,.031f/depth)-.7f)/.28f);
        p.damping=style==1?.45f*tone:style==2?.24f*tone:tone;
        p.width=.35f+.65f*size;p.dryLevel=0;p.wetLevel=.33f;verb.setParameters(p);
      }
      for(int c=0;c<ch;++c){
        float dist=delay?time*(1-.35f*c*size):time;
        float x=dist<1?dry[c]+dist*(tap(c,1)-dry[c]):tap(c,dist);
        if(!delay)x=.76f*x+.24f*tap(c,time+float(rate)*(.002f+.032f*size)*(c?.81f:1.f));
        lp[c]+=hi*(x-lp[c]);dc[c]+=lo*(lp[c]-dc[c]);wet[c]=lp[c]-dc[c];
        if(tape>0){
          float drive=1+tone*3;
          wet[c]+=tape*(std::tanh(drive*wet[c])/drive-wet[c]);
        }
        energy|=std::abs(dry[c])>1.e-9f||std::abs(x)>1.e-9f;
      }
      if(!delay){
        if(ch==2)verb.processStereo(wet,wet+1,1);else verb.processMono(wet,1);
      }
      for(int c=0;c<ch;++c){
        float feed=dry[c];
        if(delay){
          feed+=ping*((c?0.f:.5f*(dry[0]+dry[1]))-feed);
          feed+=depth*.01f*(wet[c]+ping*(wet[1-c]-wet[c]));
        }
        line.setSample(c,head,jlimit(-32.f,32.f,feed));
        // JUCE comb denormal protection can leave a sub-audible float residue.
        // Require continuous quiet, then taper that residue before clearing the tank.
        // Multiple comb residuals can sum above 3e-6 indefinitely. Only
        // fade the floor below -100 dB after 550 ms of continuous quiet.
        energy|=std::abs(wet[c])>(delay?1.e-9f:1.e-5f);
        if(!delay&&quiet>hold&&!energy)wet[c]*=jmax(0.f,1.f-float(quiet-hold)/float(rate*.05));
        float out=gain*(dry[c]+mix*(wet[c]-dry[c]));
        b.setSample(c,i,off==1?dry[c]:out+off*(dry[c]-out));
      }
      if(++head==line.getNumSamples())head=0;
      valid=jmin(valid+1,line.getNumSamples()-1);
      quiet=energy?0:quiet+1;
    }
    int h=traceHead.load(std::memory_order_relaxed);
    for(int i=0;i<n;++i){trace[h].store(.5f*(b.getSample(0,i)+b.getSample(ch-1,i)),std::memory_order_relaxed);h=(h+1)%256;}
    traceHead.store(h,std::memory_order_relaxed);
    if(quiet>hold+int(.05*rate))reset();
  }
  StringArray names()const{return delay?StringArray{"Stereo eighth","Dotted bounce","Tape slap"}:StringArray{"Studio room","Concert hall","Bright plate"};}
  void factory(int i){
    static constexpr float presets[][Count]={
      {9,.85f,24,65,95,7800,18,0,0,0},{38,4.6f,96,37,135,12400,28,0,0,1},{16,2.1f,74,18,195,15700,25,0,0,2},
      {350,28,0,0,100,9500,25,0,0,0,1,6},{375,46,0,0,135,8000,32,0,0,1,1,7},{119,21,15,60,170,5100,24,0,0,2,0,6}};
    if(!isPositiveAndBelow(i,3))return;
    program=i;
    int ix=0;for(auto* p:params)if(p){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(presets[i+(delay?3:0)][ix++]));p->endChangeGesture();}
  }
  XmlElement snapshot()const{
    XmlElement x(delay?"CrownDelay":"CrownReverb");
    x.setAttribute("program",program);
    for(auto* p:params)if(p)x.setAttribute(p->getParameterID(),double(p->getValue()));
    return x;
  }
  bool restore(const XmlElement& x){
    if(!x.hasTagName(delay?"CrownDelay":"CrownReverb"))return false;
    for(auto* p:params)if(p){double v=x.getDoubleAttribute(p->getParameterID(),-1);if(!(v>=0&&v<=1))return false;}
    for(auto* p:params)if(p)p->setValueNotifyingHost(float(x.getDoubleAttribute(p->getParameterID())));
    program=jlimit(0,2,x.getIntAttribute("program",0));
    return true;
  }
  void getStateInformation(MemoryBlock& b)override{copyXmlToBinary(snapshot(),b);}
  void setStateInformation(const void* data,int bytes)override{if(auto x=getXmlFromBinary(data,bytes))restore(*x);}
  AudioProcessorParameter* getBypassParameter()const override{return params[Bypass];}
  bool hasEditor()const override{return true;}
  AudioProcessorEditor* createEditor()override;
  bool acceptsMidi()const override{return false;}
  bool producesMidi()const override{return false;}
  int getNumPrograms()override{return 3;}
  int getCurrentProgram()override{return program;}
  void setCurrentProgram(int i)override{factory(i);}
  const String getProgramName(int i)override{return isPositiveAndBelow(i,3)?names()[i]:String();}
  void changeProgramName(int,const String&)override{}
};

#include "CrownStore.h"
struct SpaceView final : AudioProcessorEditor, private Timer {
  SpaceFX& fx;
  Suite::FxStyle skin;
  struct Field final : Component {
    SpaceView& owner;
    bool depth=false;
    explicit Field(SpaceView& o):owner(o){}
    void paint(Graphics& g)override{
      auto& f=owner.fx;auto r=getLocalBounds().toFloat().reduced(2);
      owner.skin.surface(g,r,6);
      g.setColour(Suite::steel);g.drawRoundedRectangle(r,6,1);
      g.setFont(owner.skin.font(12));g.setColour(Suite::muted);
      g.drawText(f.delay?"DELAY TAPS  /  TIME":"ROOM DECAY  /  TIME",10,4,220,18,Justification::centredLeft);
      auto plot=r.reduced(12,22);auto accent=owner.skin.accent;
      for(int i=0;i<=8;++i){g.setColour(Suite::steel.withAlpha(.55f));g.drawVerticalLine(int(plot.getX()+plot.getWidth()*i/8),plot.getY(),plot.getBottom());}
      g.drawHorizontalLine(int(plot.getCentreY()),plot.getX(),plot.getRight());
      if(f.delay){
        float ms=f.milliseconds(),feedback=f.value(SpaceFX::Depth)*.01f;
        float span=jmax(250.f,ms*8.2f);
        for(int i=1;i<=8;++i){
          float x=plot.getX()+plot.getWidth()*jmin(1.f,ms*i/span);
          float h=plot.getHeight()*.48f*std::pow(feedback,float(i-1));
          g.setGradientFill(ColourGradient(accent.withAlpha(.35f),x,plot.getCentreY()-h,
                                           accent.withAlpha(.95f),x,plot.getCentreY(),false));
          g.fillRoundedRectangle(x-2,plot.getCentreY()-h,4,jmax(2.f,2*h),2);
        }
        g.setColour(Suite::muted);g.drawText(String(ms,1)+" ms  /  "+String(feedback*100,0)+"% feedback",12,getHeight()-20,230,16,Justification::centredLeft);
      }else{
        float pre=f.value(SpaceFX::TimeMs),decay=f.value(SpaceFX::Depth);
        float span=jmax(.5f,decay*1.5f),start=plot.getX()+plot.getWidth()*jmin(.9f,pre*.001f/span);
        Path p;p.startNewSubPath(start,plot.getCentreY());
        for(int x=0;x<int(plot.getRight()-start);++x){
          float t=x/jmax(1.f,plot.getWidth())*span;
          float env=std::exp(-6.9f*t/jmax(.3f,decay))*plot.getHeight()*.44f;
          p.lineTo(start+x,plot.getCentreY()-env);
        }
        owner.skin.fillUnder(g,p,plot.getCentreY(),plot,.30f);
        g.setColour(accent);g.strokePath(p,PathStrokeType(2));
        g.drawText(String(pre,1)+" ms pre-delay  /  "+String(decay,2)+" s decay",12,getHeight()-20,260,16,Justification::centredLeft);
      }
      int head=f.traceHead.load(std::memory_order_relaxed);Path wave;
      for(int i=0;i<int(plot.getWidth());++i){float v=f.trace[(head+i*256/jmax(1,int(plot.getWidth())))%256].load(std::memory_order_relaxed);
        float y=plot.getCentreY()-jlimit(-1.f,1.f,v)*plot.getHeight()*.4f;
        if(!i)wave.startNewSubPath(plot.getX(),y);else wave.lineTo(plot.getX()+i,y);}
      owner.skin.fillUnder(g,wave,plot.getCentreY(),plot,.18f);
      g.setColour(accent.withAlpha(.65f));g.strokePath(wave,PathStrokeType(1));
    }
    void mouseDown(const MouseEvent& e)override{depth=e.mods.isShiftDown();mouseDrag(e);}
    void mouseDrag(const MouseEvent& e)override{
      auto& f=owner.fx;
      int id=depth?SpaceFX::Depth:SpaceFX::TimeMs;
      if(id==SpaceFX::TimeMs&&f.delay&&f.value(SpaceFX::Sync)>.5f)return;
      auto* p=f.params[id];float t=jlimit(0.f,1.f,float(e.x-12)/jmax(1,getWidth()-24));
      p->setValueNotifyingHost(t);
    }
  } field{*this};
  Slider dial[8];
  ComboBox bank,mode,division;
  TextButton save{"Save"},bypass{"Bypass"},sync{"Sync"};
  Array<File> files;
  std::vector<std::unique_ptr<SliderParameterAttachment>> sliders;
  std::unique_ptr<ComboBoxParameterAttachment> style,grid;
  std::unique_ptr<ButtonParameterAttachment> power,clock;
  explicit SpaceView(SpaceFX& f):AudioProcessorEditor(f),fx(f),skin(f.delay?11:10){
    skin.theme(Suite::read("KingKStudio DAW",0));setLookAndFeel(&skin);
    for(int i=0;i<8;++i){
      auto& s=dial[i];addAndMakeVisible(s);s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      s.setTextBoxStyle(Slider::TextBoxBelow,false,104,23);
      s.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
      sliders.emplace_back(std::make_unique<SliderParameterAttachment>(*fx.params[i],s));
      s.setNumDecimalPlacesToDisplay(2);s.setTextValueSuffix(fx.params[i]->getLabel());
    }
    addAndMakeVisible(field);addAndMakeVisible(bank);addAndMakeVisible(save);addAndMakeVisible(bypass);
    bypass.setClickingTogglesState(true);power=std::make_unique<ButtonParameterAttachment>(*fx.params[SpaceFX::Bypass],bypass);
    auto choices=[&](ComboBox& box,int i){
      addAndMakeVisible(box);box.addItemList(fx.params[i]->getAllValueStrings(),1);
      return std::make_unique<ComboBoxParameterAttachment>(*fx.params[i],box);
    };
    style=choices(mode,SpaceFX::Mode);
    if(fx.delay){
      addAndMakeVisible(sync);sync.setClickingTogglesState(true);
      clock=std::make_unique<ButtonParameterAttachment>(*fx.params[SpaceFX::Sync],sync);
      grid=choices(division,SpaceFX::Division);
      sync.onStateChange=[this]{enableControls();};mode.onChange=[this]{enableControls();};enableControls();
    }
    refresh();
    bank.onChange=[this]{
      int i=bank.getSelectedId();
      if(i>=1&&i<=3)fx.factory(i-1);
      else if(isPositiveAndBelow(i-100,files.size())){
        auto x=XmlDocument::parse(files[i-100]);if(!x||!fx.restore(*x))bank.setText("Invalid preset",dontSendNotification);
      }
    };
    save.onClick=[this]{CrownStore::ask(this,[s=SafePointer<SpaceView>(this)](String name){
      if(!s)return;
      auto x=s->fx.snapshot();bool ok=CrownStore::save(s->fx.getName(),name,x);
      s->refresh();s->bank.setText(ok?"Preset saved":"Save failed",dontSendNotification);
    });};
    setResizable(true,true);setResizeLimits(570,460,1000,760);setSize(720,540);startTimerHz(20);
  }
  ~SpaceView()override{stopTimer();setLookAndFeel(nullptr);}
  int lastTheme=-1;void timerCallback()override{int t=Suite::read("KingKStudio DAW",0);if(t!=lastTheme){lastTheme=t;skin.theme(t);sendLookAndFeelChange();}field.repaint();}
  void enableControls(){dial[0].setEnabled(!sync.getToggleState());division.setEnabled(sync.getToggleState());dial[3].setEnabled(mode.getSelectedId()==3);}
  void refresh(){
    bank.clear(dontSendNotification);bank.setTextWhenNothingSelected("Presets");bank.addItemList(fx.names(),1);
    files=CrownStore::files(fx.getName());if(!files.isEmpty())bank.addSectionHeading("My presets");
    int i=100;for(auto& f:files)bank.addItem(f.getFileNameWithoutExtension(),i++);
  }
  void resized()override{
    int w=getWidth(),h=(getHeight()-215)/2;
    bank.setBounds(w-349,13,174,30);save.setBounds(w-169,13,68,30);bypass.setBounds(w-95,13,80,30);
    mode.setBounds(16,60,146,29);sync.setBounds(172,60,75,29);division.setBounds(255,60,96,29);
    field.setBounds(14,94,w-28,132);
    h=(getHeight()-260)/2;
    for(int i=0;i<8;++i)dial[i].setBounds(10+i%4*(w-20)/4,250+i/4*h,(w-20)/4,h-20);
  }
  void paint(Graphics& g)override{
    skin.surface(g,getLocalBounds().toFloat());Suite::Style::finish(g,getLocalBounds().removeFromTop(54).toFloat(),skin.panelBody(),4);
    g.setColour(skin.accent);g.setFont(skin.font(19,true));g.drawText(fx.getName(),16,8,200,40,Justification::centredLeft);
    g.setFont(skin.font(14));g.setColour(Suite::muted);
    if(fx.delay)g.drawText("D  dotted    /    T  triplet",364,60,getWidth()-370,29,Justification::centredLeft);
    /* The field draws the live output and the configured timing response. */
    /*auto plot=Rectangle<float>(14,93,getWidth()-28,94);
    g.setColour(Suite::well);g.fillRoundedRectangle(plot,6);
    g.setColour(Suite::steel);g.drawRoundedRectangle(plot,6,1);
    g.setColour(Suite::muted);g.setFont(skin.font(12));
    g.drawText(fx.delay?"DELAY TAPS  /  OUTPUT":"DECAY FIELD  /  OUTPUT",21,95,210,18,Justification::centredLeft);
    auto r=plot.reduced(12,22);int h=fx.traceHead.load(std::memory_order_relaxed);
    Path wave;
    for(int x=0;x<int(r.getWidth());++x){float v=fx.trace[(h+x*256/jmax(1,int(r.getWidth())))%256].load(std::memory_order_relaxed);
      float y=r.getCentreY()-jlimit(-1.f,1.f,v)*r.getHeight()*.45f;
      if(!x)wave.startNewSubPath(r.getX(),y);else wave.lineTo(r.getX()+x,y);}
    g.setColour(skin.accent);g.strokePath(wave,PathStrokeType(1.3f));
    float decay=fx.delay?fx.value(SpaceFX::Depth)*.01f:.65f;
    for(int i=1;i<=8;++i){float x=r.getX()+r.getWidth()*i/9;
      g.setColour(skin.accent.withAlpha(.18f+.4f*std::pow(decay,float(i))));
      g.drawVerticalLine(int(x),r.getCentreY()-r.getHeight()*.45f*std::pow(decay,float(i-1)),r.getCentreY()+r.getHeight()*.45f*std::pow(decay,float(i-1)));}
    */
    for(int i=0;i<8;++i){
      auto r=dial[i].getBounds().expanded(-3,15).translated(0,-8);
      Suite::Style::finish(g,r.toFloat(),skin.panelBody(),6);
      g.setColour(dial[i].isEnabled()?Suite::white:Suite::muted);
      g.drawText(fx.params[i]->getName(30),r.removeFromTop(26),Justification::centred);
    }
  }
};
inline AudioProcessorEditor* SpaceFX::createEditor(){return new SpaceView(*this);}
}

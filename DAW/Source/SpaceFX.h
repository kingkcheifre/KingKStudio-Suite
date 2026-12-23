#pragma once
#include "Suite.h"
#include "KnobPrecision.h"
#include "CrownAssetFace.h"
#include "CrownImageControls.h"
#include <juce_dsp/juce_dsp.h>
#include <complex>
namespace kks {
using namespace juce;
// One zero-latency processor for built-in slots and the two VST3 wrappers.
// Adapted from KingKVox Echo and Space. No dependency on the vocal processor.
struct SpaceFX final : AudioPluginInstance {
  const bool delay;
  enum {TimeMs,Depth,Shape,Tone,Low,High,Mix,Level,Bypass,Mode,Sync,Division,
        RoomType,ReverbEngine,Diffusion,Width,Early,Bass,Treble,ModRate,ModDepth,
        DelayMode,Wear,Flutter,DelayRate,DelayDepth,Saturation,DelayWidth,DelayTone,Count};
  std::array<RangedAudioParameter*,Count> params{};
  std::array<SmoothedValue<float>,Count> smooth;
  AudioBuffer<float> line;
  std::array<Reverb,5> roomVerb;
  int activeRoom=-1, previousRoom=-1;
  int roomFade=0, roomFadeLength=1;
  std::array<dsp::Convolution,5> roomConvolution;
  AudioBuffer<float> convolutionBuffer;
  float reverbBass[2]{},reverbTreble[2]{};
  double modPhase=0;
  double flutterPhase=0;
  double rate=44100;
  float lp[2]{},dc[2]{};
  int head=0,valid=0,quiet=0;
  bool awake=false;
  int program=0;
  std::array<std::atomic<float>,256> trace{};std::atomic<int> traceHead{0};
  std::array<std::atomic<float>,1024> wetTrace{};
  std::atomic<int> wetHead{0};
  std::atomic<float> wetActivity{0};
  float activityState=0;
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
      add(DelayMode,new AudioParameterChoice(ParameterID{"delayMode",1},"Delay mode",
        {"Follow style","Tape","Analog","Modern","Clean"},0));
      dial(Wear,"wear","Wear",0,100,0," %");
      dial(Flutter,"flutter","Wow and flutter",0,100,0," %");
      dial(DelayRate,"delayRate","Modulation rate",.05f,10,.3f," Hz");
      dial(DelayDepth,"delayDepth","Modulation depth",0,100,0," %");
      dial(Saturation,"saturation","Tape saturation",0,100,0," %");
      dial(DelayWidth,"delayWidth","Stereo width",0,200,100," %");
      dial(DelayTone,"delayTone","Tone frequency",200,20000,12000," Hz",.6f);
    } else {
      add(RoomType,new AudioParameterChoice(ParameterID{"roomType",1},"Space",
        {"Follow style","Studio room","Concert hall","Plate","Chamber","Ambience"},0));
      add(ReverbEngine,new AudioParameterChoice(ParameterID{"reverbEngine",1},"Reverb engine",
        {"Algorithmic","Hybrid convolution"},0));
      dial(Diffusion,"diffusion","Diffusion",0,100,100," %");
      dial(Width,"width","Width",0,100,100," %");
      dial(Early,"early","Early reflections",-60,6,0," dB");
      dial(Bass,"bass","Bass",-12,12,0," dB");
      dial(Treble,"treble","Treble",-12,12,0," dB");
      dial(ModRate,"modRate","Modulation rate",.05f,5, .5f," Hz");
      dial(ModDepth,"modDepth","Modulation depth",0,100,0," %");
    }
  }
  int roomIndex()const {
    int selected=int(value(RoomType));
    return selected?selected-1:int(value(Mode));
  }
  static const char* roomName(int i){
    static constexpr const char* names[]={"Studio room","Concert hall","Plate","Chamber","Ambience"};
    return names[jlimit(0,4,i)];
  }
  // Deterministic stereo impulse responses, prepared off the audio thread.
  // The room-specific early reflections feed the existing adjustable late tail.
  void prepareRooms(double sr,int block){
    for(int room=0;room<5;++room){
      int length=int(sr*(room==1?.32:room==4?.42:room==3?.23:.16));
      AudioBuffer<float> ir(2,jmax(16,length));ir.clear();
      uint32 seed=0x67452301u+uint32(room)*7919u;
      for(int c=0;c<2;++c){
        float lp=0;
        for(int i=1;i<ir.getNumSamples();++i){
          seed=1664525u*seed+1013904223u;
          float n=float(int32(seed>>8)-8388608)/8388608.f;
          lp+=float(.08+.04*room)*(n-lp);
          float t=float(i/sr),env=std::exp(-t/float(.025+.025*room));
          float signal=room==2?std::sin(float(6.2831853*(730+97*c)*t))*.08f+lp*.12f:lp;
          ir.setSample(c,i,signal*env);
        }
        const double times[5][4]={{.004,.009,.017,.029},{.013,.027,.041,.073},
                                 {.001,.003,.007,.013},{.007,.015,.032,.051},{.019,.036,.068,.11}};
        for(int k=0;k<4;++k){
          int at=jlimit(1,ir.getNumSamples()-1,int(sr*times[room][k]*(1+.035*c)));
          ir.addSample(c,at,float((k%2?-.65:1.)/(1+k*.8)));
        }
      }
      auto& conv=roomConvolution[room];
      conv.loadImpulseResponse(std::move(ir),sr,dsp::Convolution::Stereo::yes,
        dsp::Convolution::Trim::no,dsp::Convolution::Normalise::yes);
      conv.prepare({sr,juce::uint32(jmax(1,block)),2});
    }
    convolutionBuffer.setSize(2,jmax(1,block));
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
  void prepareToPlay(double sr,int block)override{
    rate=sr;line.setSize(2,int(sr*(delay?10.0:.5))+4);line.clear();
    if(!delay){for(auto& verb:roomVerb)verb.setSampleRate(sr);roomFadeLength=jmax(1,int(sr*.05));prepareRooms(sr,block);}
    for(auto& s:smooth)s.reset(sr,.025);
    reset();
  }
  void reset()override{
    awake=false;head=valid=quiet=0;lp[0]=lp[1]=dc[0]=dc[1]=0;
    reverbBass[0]=reverbBass[1]=reverbTreble[0]=reverbTreble[1]=0;
    modPhase=flutterPhase=0;
    for(auto& sample:wetTrace)sample.store(0,std::memory_order_relaxed);
    wetHead.store(0,std::memory_order_relaxed);wetActivity.store(0,std::memory_order_relaxed);activityState=0;
    if(!delay){for(auto& verb:roomVerb)verb.reset();for(auto& conv:roomConvolution)conv.reset();activeRoom=previousRoom=-1;roomFade=0;}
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
    int room=delay?0:roomIndex();
    bool explicitRoom=!delay;
    if(!delay&&room!=activeRoom){
      previousRoom=activeRoom;activeRoom=room;
      roomVerb[room].reset();roomConvolution[room].reset();
      roomFade=previousRoom<0?0:roomFadeLength;
    }
    static constexpr float roomScale[]={.72f,1.18f,.90f,.82f,1.28f};
    static constexpr float roomDamping[]={.08f,-.08f,.18f,.12f,.22f};
    static constexpr float roomWidth[]={.78f,1.f,.95f,.72f,.90f};
    if(!delay&&room>=3)style=0;
    bool convolution=!delay&&int(value(ReverbEngine))==1;
    float width=delay?1:value(Width)*.01f,diff=delay?1:value(Diffusion)*.01f;
    float bassGain=delay?0:Decibels::decibelsToGain(value(Bass))-1;
    float trebleGain=delay?0:Decibels::decibelsToGain(value(Treble))-1;
    float earlyGain=delay?0:Decibels::decibelsToGain(value(Early));
    double modStep=delay?0:6.28318530718*value(ModRate)/rate;
    float modAmount=delay?0:float(rate*.008)*value(ModDepth)*.01f;
    int delayMode=delay?int(value(DelayMode)):0;
    float wear=delay?value(Wear)*.01f:0,flutter=delay?value(Flutter)*.01f:0;
    float sat=delay?value(Saturation)*.01f:0,stereoWidth=delay?value(DelayWidth)*.01f:1;
    double delayModStep=delay?6.28318530718*value(DelayRate)/rate:0;
    float delayModDepth=delay?float(rate*.005)*value(DelayDepth)*.01f:0;
    float toneCoef=delay?float(1-std::exp(-6.2831853*jmin(double(value(DelayTone)),rate*.47)/rate)):1;
    int convolutionOffset=0,convolutionLength=0;
    target(Mode,delay&&style==1&&ch==2?1.f:0.f);
    target(Sync,delay&&style==2&&!delayMode?1.f:0.f);
    // Keep a full delay period on either side of a time ramp, including sparse echoes.
    int hold=delay?int(jmax(smooth[TimeMs].getCurrentValue(),smooth[TimeMs].getTargetValue())+.1*rate):int(.55*rate);
    awake=true;
    int wetPos=wetHead.load(std::memory_order_relaxed);
    double wetEnergy=0;
    for(int i=0;i<n;++i){
      if(convolution&&convolutionOffset>=convolutionLength){
        convolutionLength=jmin(n-i,convolutionBuffer.getNumSamples());
        if(convolutionLength<=0)break;
        convolutionOffset=0;
        for(int c=0;c<2;++c)
          convolutionBuffer.copyFrom(c,0,b,jmin(c,ch-1),i,convolutionLength);
        auto block=dsp::AudioBlock<float>(convolutionBuffer).getSubBlock(0,size_t(convolutionLength));
        dsp::ProcessContextReplacing<float> context(block);
        roomConvolution[room].process(context);
      }
      float time=smooth[TimeMs].getNextValue(),depth=smooth[Depth].getNextValue();
      float size=smooth[Shape].getNextValue(),tone=smooth[Tone].getNextValue();
      float lo=smooth[Low].getNextValue(),hi=smooth[High].getNextValue();
      float mix=smooth[Mix].getNextValue(),gain=smooth[Level].getNextValue(),off=smooth[Bypass].getNextValue();
      float ping=smooth[Mode].getNextValue(),tape=smooth[Sync].getNextValue();
      float dry[]={b.getSample(0,i),b.getSample(ch-1,i)},wet[2]{},earlySignal[2]{};
      float roomTime=time;
      float delayMod=0;
      if(delayMode){
        delayMod=delayModDepth*float(std::sin(modPhase))
          +flutter*float(rate*.0007*std::sin(flutterPhase));
        modPhase+=delayModStep;flutterPhase+=6.28318530718*5.7/rate;
        if(modPhase>=6.28318530718)modPhase-=6.28318530718;
        if(flutterPhase>=6.28318530718)flutterPhase-=6.28318530718;
      }
      if(!delay&&modAmount>0)roomTime=jlimit(0.f,float(line.getNumSamples()-2),
        time+float(std::sin(modPhase))*modAmount);
      if(!delay){modPhase+=modStep;if(modPhase>=6.28318530718)modPhase-=6.28318530718;}
      bool energy=false;
      if(!delay&&!(i%32)){
        Reverb::Parameters p;
        // Map nominal decay to JUCE comb feedback (average comb period ~31 ms).
        float decay=depth*(explicitRoom?roomScale[room]:1.f);
        p.roomSize=jlimit(0.f,1.f,(std::pow(.001f,.031f/decay)-.7f)/.28f);
        p.damping=style==1?.45f*tone:style==2?.24f*tone:tone;
        if(explicitRoom)p.damping=jlimit(0.f,1.f,p.damping+roomDamping[room]);
        p.width=(.35f+.65f*size)*width*(explicitRoom?roomWidth[room]:1.f);
        p.dryLevel=0;p.wetLevel=.33f;
        roomVerb[room].setParameters(p);
        if(roomFade>0&&previousRoom>=0)roomVerb[previousRoom].setParameters(p);
      }
      for(int c=0;c<ch;++c){
        float dist=delay?time*(1-.35f*c*size):roomTime;
        if(delayMode)dist=jlimit(1.f,float(line.getNumSamples()-2),dist+delayMod);
        float x=dist<1?dry[c]+dist*(tap(c,1)-dry[c]):tap(c,dist);
        if(!delay){
          float early=tap(c,roomTime+float(rate)*(.002f+.032f*size)*(c?.81f:1.f));
          if(explicitRoom){
            static constexpr float earlyTime[]={.009f,.027f,.003f,.015f,.036f};
            float reflection=tap(c,roomTime+float(rate)*earlyTime[room]*(c?1.07f:1.f));
            early=.65f*early+.35f*reflection;
            static constexpr float reflections[5][3]={{.004f,.009f,.017f},{.013f,.027f,.041f},
              {.001f,.003f,.007f},{.007f,.015f,.032f},{.019f,.036f,.068f}};
            static constexpr float weights[5][3]={{.52f,.31f,.17f},{.40f,.35f,.25f},
              {.23f,-.34f,.43f},{.48f,-.29f,.23f},{.30f,.34f,.36f}};
            float taps=0;
            for(int k=0;k<3;++k)
              taps+=weights[room][k]*tap(c,roomTime+float(rate)*reflections[room][k]*(.65f+.7f*size)*(c?1.07f:1.f));
            early=.45f*early+.55f*taps;
          }
          earlySignal[c]=early*diff;
          x=.76f*x+.24f*(early*diff+x*(1-diff));
          if(convolution)x=convolutionBuffer.getSample(c,convolutionOffset);
        }
        lp[c]+=hi*(x-lp[c]);dc[c]+=lo*(lp[c]-dc[c]);wet[c]=lp[c]-dc[c];
        if(delayMode){
          float cutoff=delayMode==1?toneCoef*(1-.65f*wear)*(1-.35f*tone):delayMode==2?toneCoef*.72f:
                       delayMode==3?toneCoef:1.f;
          reverbTreble[c]+=cutoff*(wet[c]-reverbTreble[c]);
          wet[c]=delayMode==4?wet[c]:reverbTreble[c];
          float drive=1+4*sat+(delayMode==1?2*tone:delayMode==2?1.5f:0);
          if(drive>1)wet[c]=std::tanh(wet[c]*drive)/std::tanh(drive);
        }
        if(tape>0){
          float drive=1+tone*3;
          wet[c]+=tape*(std::tanh(drive*wet[c])/drive-wet[c]);
        }
        energy|=std::abs(dry[c])>1.e-9f||std::abs(x)>1.e-9f;
      }
      if(!delay){
        float previous[2]={wet[0],wet[1]};
        if(ch==2)roomVerb[room].processStereo(wet,wet+1,1);
        else roomVerb[room].processMono(wet,1);
        if(roomFade>0&&previousRoom>=0){
          if(ch==2)roomVerb[previousRoom].processStereo(previous,previous+1,1);
          else roomVerb[previousRoom].processMono(previous,1);
          float blend=1.f-float(roomFade)/roomFadeLength;
          for(int c=0;c<ch;++c)wet[c]=previous[c]+blend*(wet[c]-previous[c]);
          --roomFade;
        }
        for(int c=0;c<ch;++c){
          reverbBass[c]+=.04f*(wet[c]-reverbBass[c]);
          reverbTreble[c]+=.4f*(wet[c]-reverbTreble[c]);
          wet[c]+=bassGain*reverbBass[c]+trebleGain*(wet[c]-reverbTreble[c]);
          wet[c]+=earlyGain*.22f*earlySignal[c];
        }
      }
      if(delayMode&&ch==2){
        float mid=.5f*(wet[0]+wet[1]),side=.5f*(wet[0]-wet[1])*stereoWidth;
        wet[0]=mid+side;wet[1]=mid-side;
      }
      for(int c=0;c<ch;++c){
        if(!delay&&c==0){
          float sample=ch==2?.5f*(wet[0]+wet[1]):wet[0];
          wetTrace[wetPos].store(sample,std::memory_order_relaxed);wetPos=(wetPos+1)%1024;
          wetEnergy+=ch==2?.5*(double(wet[0])*wet[0]+double(wet[1])*wet[1]):double(wet[0])*wet[0];
        }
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
      if(convolution)++convolutionOffset;
      valid=jmin(valid+1,line.getNumSamples()-1);
      quiet=energy?0:quiet+1;
    }
    if(!delay){
      wetHead.store(wetPos,std::memory_order_relaxed);
      float rms=std::sqrt(float(wetEnergy/jmax(1,n)));
      float release=float(std::exp(-double(n)/(.16*rate)));
      activityState=rms>activityState?rms:rms+(activityState-rms)*release;
      wetActivity.store(activityState,std::memory_order_relaxed);
    }
    int h=traceHead.load(std::memory_order_relaxed);
    for(int i=0;i<n;++i){trace[h].store(.5f*(b.getSample(0,i)+b.getSample(ch-1,i)),std::memory_order_relaxed);h=(h+1)%256;}
    traceHead.store(h,std::memory_order_relaxed);
    if(quiet>hold+int(.05*rate))reset();
  }
  StringArray names()const{return delay?StringArray{"Stereo eighth","Dotted bounce","Tape slap"}:StringArray{"Studio room","Concert hall","Bright plate","Chamber","Ambience"};}
  void factory(int i){
    static constexpr float presets[][Count]={
      {9,.85f,24,65,95,7800,18,0,0,0},{38,4.6f,96,37,135,12400,28,0,0,1},{16,2.1f,74,18,195,15700,25,0,0,2},
      {350,28,0,0,100,9500,25,0,0,0,1,6},{375,46,0,0,135,8000,32,0,0,1,1,7},{119,21,15,60,170,5100,24,0,0,2,0,6}};
    if(!isPositiveAndBelow(i,delay?3:5))return;
    program=i;
    static constexpr float additional[2][8]={{12,1.3f,39,48,110,10400,23,0},{4,.65f,78,64,150,14500,20,0}};
    for(int ix=0;ix<Count;++ix)if(auto* p=params[ix]){
      p->beginChangeGesture();
      float setting=i<3?presets[i+(delay?3:0)][ix]:ix<8?additional[i-3][ix]:0.f;
      p->setValueNotifyingHost(ix>=RoomType?(ix==RoomType&&!delay&&i>=3?p->convertTo0to1(float(i+1)):p->getDefaultValue()):p->convertTo0to1(setting));
      p->endChangeGesture();
    }
    if(!delay){
      // Diffusion, width, early reflections, bass, treble and modulation.
      static constexpr float states[5][7]={{72,76,-4,1,-1,.5f,0},{94,100,-8,2,-2,.35f,8},
        {98,95,-12,-2,2,.7f,5},{82,72,-5,0,-1,.45f,3},{88,100,-11,1,-3,.25f,12}};
      for(int k=0;k<7;++k){auto* p=params[Diffusion+k];p->setValueNotifyingHost(p->convertTo0to1(states[i][k]));}
    }
  }
  XmlElement snapshot()const{
    XmlElement x(delay?"CrownDelay":"CrownReverb");
    x.setAttribute("program",program);
    for(auto* p:params)if(p)x.setAttribute(p->getParameterID(),double(p->getValue()));
    return x;
  }
  bool restore(const XmlElement& x){
    if(!x.hasTagName(delay?"CrownDelay":"CrownReverb"))return false;
    for(int i=0;i<Count;++i)if(auto* p=params[i]){
      double v=x.getDoubleAttribute(p->getParameterID(),i>=RoomType?p->getDefaultValue():-1);
      if(!(v>=0&&v<=1))return false;
    }
    for(int i=0;i<Count;++i)if(auto* p=params[i])
      p->setValueNotifyingHost(float(x.getDoubleAttribute(p->getParameterID(),i>=RoomType?p->getDefaultValue():0)));
    program=jlimit(0,delay?2:4,x.getIntAttribute("program",0));
    return true;
  }
  void getStateInformation(MemoryBlock& b)override{copyXmlToBinary(snapshot(),b);}
  void setStateInformation(const void* data,int bytes)override{if(auto x=getXmlFromBinary(data,bytes))restore(*x);}
  AudioProcessorParameter* getBypassParameter()const override{return params[Bypass];}
  bool hasEditor()const override{return true;}
  AudioProcessorEditor* createEditor()override;
  bool acceptsMidi()const override{return false;}
  bool producesMidi()const override{return false;}
  int getNumPrograms()override{return delay?3:5;}
  int getCurrentProgram()override{return program;}
  void setCurrentProgram(int i)override{factory(i);}
  const String getProgramName(int i)override{return isPositiveAndBelow(i,delay?3:5)?names()[i]:String();}
  void changeProgramName(int,const String&)override{}
};

#include "CrownStore.h"
struct SpaceView final : AudioProcessorEditor, private Timer {
  SpaceFX& fx;
  CrownAssetFace skin;
  struct RoomPicture final : Component {
    SpaceView& owner;
    std::array<Image,5> pictures;
    explicit RoomPicture(SpaceView& o):owner(o){
      const char* keys[]={"CrownRoomStudio_png","CrownRoomHall_png","CrownRoomPlate_png","CrownRoomChamber_png","CrownRoomAmbience_png"};
      for(int i=0;i<5;++i){int n=0;auto* data=BinaryData::getNamedResource(keys[i],n);
        if(data)pictures[i]=ImageFileFormat::loadFrom(data,n);}
    }
    void paint(Graphics& g)override{
      int index=owner.fx.roomIndex();
      g.addTransform(AffineTransform::scale(getWidth()/690.f,getHeight()/317.f));
      auto frame=owner.skin.source.getClippedImage({360,110,690,317});
      if(frame.isValid())g.drawImage(frame,0,0,690,317,0,0,690,317);
      auto picture=Rectangle<float>(31,0,630,276);
      g.setColour(Colour(0xff101c1d));g.fillRect(picture);
      if(pictures[index].isValid())g.drawImage(pictures[index],picture,RectanglePlacement::centred|RectanglePlacement::fillDestination);
      {
        Graphics::ScopedSaveState saved(g);g.reduceClipRegion(picture.toNearestInt());
        auto strip=Rectangle<float>(picture.getX(),picture.getBottom()-38,picture.getWidth(),38);
        g.setColour(Colour(0xff081416).withAlpha(.84f));g.fillRect(strip);
        int head=owner.fx.wetHead.load(std::memory_order_relaxed);
        Path wave;
        for(int x=0;x<int(strip.getWidth());++x){
          int i=(head+x*1024/jmax(1,int(strip.getWidth())))%1024;
          float v=owner.fx.wetTrace[i].load(std::memory_order_relaxed);
          float y=strip.getCentreY()-jlimit(-1.f,1.f,v)*strip.getHeight()*.45f;
          if(!x)wave.startNewSubPath(strip.getX(),y);else wave.lineTo(strip.getX()+x,y);
        }
        g.setColour(owner.skin.glow());g.strokePath(wave,PathStrokeType(1.2f));
        float activity=jlimit(0.f,1.f,owner.fx.wetActivity.load(std::memory_order_relaxed));
        g.fillRect(strip.getX(),strip.getBottom()-2,strip.getWidth()*activity,2.f);
      }      g.setColour(Colour(0xff101c1d));g.fillRect(18,276,658,41);
      g.setColour(Colour(0xffd9e6e4));g.setFont(Font("Segoe UI",20.f,Font::plain));
      const String engine = int(owner.fx.value(SpaceFX::ReverbEngine)) ? "Hybrid" : "Algorithmic";
      g.drawText(String(SpaceFX::roomName(index))+"  /  "+String(owner.fx.value(SpaceFX::Depth),2)+" s  /  "+engine,Rectangle<int>(24,276,632,41),Justification::centredLeft);
    }
    void mouseDown(const MouseEvent& e)override{
      if(e.x<getWidth()*31/690||e.x>getWidth()*661/690)
        owner.selectRoom((owner.fx.roomIndex()+(e.x<getWidth()/2?4:1))%5);
    }
  } roomPicture{*this};
  struct PagePanel final : Component {
    SpaceView& owner;
    explicit PagePanel(SpaceView& o):owner(o){}
    void paint(Graphics& g)override{
      auto strip=owner.skin.source.getClippedImage({300,550,12,222});
      if(strip.isValid())g.drawImage(strip,getLocalBounds().toFloat());
      else {g.setColour(Colour(0xff101c1d));g.fillAll();}
      const char* names[3][2]={{"Bass","Treble"},{"Low cut","High cut"},{"Rate","Depth"}};
      int page=jlimit(1,3,owner.roomPage)-1;
      const int ids[3][2]={{SpaceFX::Bass,SpaceFX::Treble},{SpaceFX::Low,SpaceFX::High},
                           {SpaceFX::ModRate,SpaceFX::ModDepth}};
      g.addTransform(AffineTransform::scale(getWidth()/1496.f,getHeight()/240.f));
      g.setColour(Colour(0xffd4e3e1));g.setFont(Font("Segoe UI",22.f,Font::plain));
      for(int i=0;i<2;++i){
        int x=i?872:690;g.drawText(names[page][i],x-60,18,120,28,Justification::centred);
        auto* p=owner.fx.params[ids[page][i]];
        auto text=p->getText(p->getValue(),20)+p->getLabel();
        g.drawText(text,x-70,165,140,30,Justification::centred);
      }
    }
  } pagePanel{*this};
  std::array<Slider,SpaceFX::Count> extraDial;
  std::array<CrownImageButton,5> roomButtons,roomPages;
  std::array<CrownImageButton,2> dryWet;
  struct FaceHeader final : Component {
    SpaceView& o;
    explicit FaceHeader(SpaceView& owner):o(owner){}
    void paint(Graphics& g) override {
      auto src=o.skin.source.getClippedImage({0,0,1536,90});
      if(src.isValid())g.drawImage(src,getLocalBounds().toFloat());
      auto r=getLocalBounds().toFloat();
      auto area=o.fx.delay?Rectangle<float>(r.getWidth()*.37f,0,r.getWidth()*.27f,r.getHeight()):
        Rectangle<float>(r.getWidth()*931/1536.f,r.getHeight()*.16f,r.getWidth()*217/1536.f,r.getHeight()*.62f);
      g.setColour(Colour(0xff171918));g.fillRoundedRectangle(area.reduced(1,3),3);
      g.setColour(Colour(0xffe0d4c2));g.setFont(Font("Segoe UI",jmax(10.f,r.getHeight()*.32f),Font::plain));
      g.drawFittedText(o.bank.getText(),
        area.toNearestInt().reduced(2),Justification::centred,1,.7f);
    }
    void mouseUp(const MouseEvent& e) override {
      int x=roundToInt(1536.*e.x/jmax(1,getWidth()));
      auto step=[this](int delta){
        int id=o.bank.getSelectedId();
        int n= o.bank.getNumItems(); if(n<1)return;
        int pos=0;for(int i=0;i<n;++i)if(o.bank.getItemId(i)==id)pos=i;
        o.bank.setSelectedItemIndex((pos+delta+n)%n,sendNotificationSync);repaint();
      };
      if(o.fx.delay){
        if(x<560&&x>510){step(-1);return;}
        if(x>970&&x<1025){step(1);return;}
        if(x>=1250&&x<1320){if(o.save.onClick)o.save.onClick();return;}
        if(x>=1330&&x<1400){
          PopupMenu menu;menu.addItem(1,"Delete user preset",o.bank.getSelectedId()>=100);
          menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[w=SafePointer<FaceHeader>(this)](int n){
            if(!w||n!=1)return;int ix=w->o.bank.getSelectedId()-100;
            if(isPositiveAndBelow(ix,w->o.files.size())){auto f=w->o.files[ix];
              AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Delete user preset",f.getFileNameWithoutExtension(),"Delete","Cancel",w,
                ModalCallbackFunction::create([w,f](int result){if(w&&result){f.deleteFile();w->o.refresh();w->repaint();}}));}
          });return;
        }
        if(x>=1410){if(o.more.onClick)o.more.onClick();return;}
      }else{
        if(x>=1200&&x<1257){step(-1);return;}
        if(x>=1257&&x<1320){step(1);return;}
        if(x>=1340&&x<1440){if(o.abState.isEmpty())o.abState=o.fx.snapshot().toString();
          else {auto current=o.fx.snapshot().toString();if(auto xml=XmlDocument::parse(o.abState))o.fx.restore(*xml);o.abState=current;}return;}
        if(x>=1450){if(o.more.onClick)o.more.onClick();return;}
        if(x>=910&&x<1195){
          PopupMenu menu;
          for(int i=0;i<o.bank.getNumItems();++i)
            menu.addItem(i+1,o.bank.getItemText(i),true,o.bank.getSelectedItemIndex()==i);
          menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[w=SafePointer<FaceHeader>(this)](int n){
            if(w&&n>0){w->o.bank.setSelectedItemIndex(n-1,sendNotificationSync);w->repaint();}
          });return;
        }
        return;
      }
      PopupMenu menu;for(int i=0;i<o.bank.getNumItems();++i)menu.addItem(i+1,o.bank.getItemText(i),true,o.bank.getSelectedItemIndex()==i);
      menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[w=SafePointer<FaceHeader>(this)](int id){
        if(w&&id){w->o.bank.setSelectedItemIndex(id-1,sendNotificationSync);w->repaint();}
      });
    }
  } faceHeader{*this};
  String abState;
  std::array<CrownImageButton,4> delayButtons;
  std::array<CrownImageButton,3> characterButtons;
  std::array<CrownImageButton,2> sectionPower;
  std::array<float,2> sectionLevels{25,42};
  ComboBox delayModeBox;
  std::unique_ptr<ComboBoxParameterAttachment> delayModeLink;
  Slider modDepthMirror;
  std::unique_ptr<SliderParameterAttachment> modDepthLink;
  std::array<float,3> characterValues{42,20,20};
  ComboBox roomEngine,roomType;
  int roomPage=0;
  void selectRoom(int i){
    auto* p=fx.params[SpaceFX::RoomType];p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(float(i+1)));p->endChangeGesture();
    roomPicture.repaint();syncRooms();
  }
  void syncRooms(){
    if(fx.delay)return;
    constexpr int order[]={1,0,2,3,4};
    for(int i=0;i<5;++i)roomButtons[i].setSelected(order[i]==fx.roomIndex());
    dryWet[0].setSelected(fx.value(SpaceFX::Mix)<=.001f);
    dryWet[1].setSelected(fx.value(SpaceFX::Mix)>=99.999f);
  }
  struct Field final : Component {
    SpaceView& owner;
    bool depth=false;RangedAudioParameter* active=nullptr;
    explicit Field(SpaceView& o):owner(o){}
    void paint(Graphics& g)override{
      auto& f=owner.fx;auto r=getLocalBounds().toFloat().reduced(2);
      if(!f.delay){
        g.setColour(Colour(0xff081416));g.fillRoundedRectangle(r,5);
        auto plot=r.reduced(5,4);
        Graphics::ScopedSaveState clip(g);g.reduceClipRegion(plot.toNearestInt());
        g.setColour(Colour(0xff29434a));
        for(int i=1;i<6;++i)g.drawVerticalLine(int(plot.getX()+plot.getWidth()*i/6),plot.getY(),plot.getBottom());
        for(int i=1;i<4;++i)g.drawHorizontalLine(int(plot.getY()+plot.getHeight()*i/4),plot.getX(),plot.getRight());
        dsp::FFT fft(10);std::array<float,2048> bins{};
        int head=f.wetHead.load(std::memory_order_relaxed);
        for(int i=0;i<1024;++i)
          bins[i]=f.wetTrace[(head+i)%1024].load(std::memory_order_relaxed)*(.5f-.5f*std::cos(6.28318530718f*i/1023));
        fft.performFrequencyOnlyForwardTransform(bins.data());
        Path curve;
        for(int x=0;x<int(plot.getWidth());++x){
          double hz=30*std::pow(20000./30.,x/plot.getWidth());
          float bin=float(jlimit(1.,510.,hz*1024/f.rate));int k=int(bin);
          float mag=bins[k]+(bin-k)*(bins[k+1]-bins[k]);
          float db=Decibels::gainToDecibels(mag/256,-90.f);
          float y=plot.getBottom()-jlimit(0.f,1.f,(db+80)/80)*plot.getHeight();
          if(!x)curve.startNewSubPath(plot.getX(),y);else curve.lineTo(plot.getX()+x,y);
        }
        owner.skin.fillUnder(g,curve,plot.getBottom(),plot,.22f);
        g.setColour(owner.skin.glow());g.strokePath(curve,PathStrokeType(1.4f));return;
      }      if(!owner.skin.showArt){
        g.setColour(Colour(0xff10181b));g.fillRoundedRectangle(r,6);
        g.setColour(owner.skin.shade(Suite::steel));g.drawRoundedRectangle(r,6,1);
      }
      g.setFont(owner.skin.font(12));g.setColour(owner.skin.shade(Suite::muted));
      g.drawText(f.delay?"DELAY TAPS  /  TIME":"ROOM DECAY  /  TIME",10,4,220,18,Justification::centredLeft);

      if(!f.delay&&!owner.skin.showArt){
        // Engraved hall perspective behind the measured output and decay field.
        auto hall=r.reduced(12,22);
        Graphics::ScopedSaveState state(g);g.reduceClipRegion(hall.toNearestInt());
        auto left=hall.getX(),right=hall.getRight(),top=hall.getY(),bottom=hall.getBottom();
        auto cx=hall.getCentreX(),cy=hall.getY()+hall.getHeight()*.49f;
        auto back=Rectangle<float>(cx-hall.getWidth()*.24f,cy-hall.getHeight()*.18f,hall.getWidth()*.48f,hall.getHeight()*.36f);
        Path ceiling;ceiling.startNewSubPath(left,top);ceiling.lineTo(right,top);ceiling.lineTo(back.getRight(),back.getY());ceiling.lineTo(back.getX(),back.getY());ceiling.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0xff5a402e).withAlpha(.40f),cx,top,Colour(0xff261c16).withAlpha(.18f),cx,cy,false));g.fillPath(ceiling);
        g.setColour(Colour(0xff967455).withAlpha(.20f));
        for(int i=0;i<=10;++i){
          float t=i/10.f;
          g.drawLine(left,top+hall.getHeight()*t,back.getX(),back.getY()+back.getHeight()*t,.8f);
          g.drawLine(right,top+hall.getHeight()*t,back.getRight(),back.getY()+back.getHeight()*t,.8f);
          g.drawLine(left+hall.getWidth()*t,top,back.getX()+back.getWidth()*t,back.getY(),.7f);
          g.drawLine(left+hall.getWidth()*t,bottom,back.getX()+back.getWidth()*t,back.getBottom(),.7f);
        }
        g.drawRect(back,1);
      }
      auto plot=r.reduced(12,22);auto accent=owner.skin.glow();
      for(int i=0;i<=8;++i){g.setColour(owner.skin.shade(Suite::steel).withAlpha(.55f));g.drawVerticalLine(int(plot.getX()+plot.getWidth()*i/8),plot.getY(),plot.getBottom());}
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
        g.setColour(owner.skin.shade(Suite::muted));g.drawText(String(ms,1)+" ms  /  "+String(feedback*100,0)+"% feedback",12,getHeight()-20,230,16,Justification::centredLeft);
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
      if(f.delay)return; // The tap display represents delay timing, not the input waveform.
      int head=f.traceHead.load(std::memory_order_relaxed);Path wave;
      for(int i=0;i<int(plot.getWidth());++i){float v=f.trace[(head+i*256/jmax(1,int(plot.getWidth())))%256].load(std::memory_order_relaxed);
        float y=plot.getCentreY()-jlimit(-1.f,1.f,v)*plot.getHeight()*.4f;
        if(!i)wave.startNewSubPath(plot.getX(),y);else wave.lineTo(plot.getX()+i,y);}
      owner.skin.fillUnder(g,wave,plot.getCentreY(),plot,.18f);
      g.setColour(accent.withAlpha(.65f));g.strokePath(wave,PathStrokeType(1));
    }
    ~Field()override{if(active)active->endChangeGesture();}
    void mouseDown(const MouseEvent& e)override{
      if(!owner.fx.delay||!e.mods.isLeftButtonDown())return;
      depth=e.mods.isShiftDown();
      int id=depth?SpaceFX::Depth:SpaceFX::TimeMs;
      if(id==SpaceFX::TimeMs&&owner.fx.value(SpaceFX::Sync)>.5f)return;
      active=owner.fx.params[id];active->beginChangeGesture();mouseDrag(e);
    }
    void mouseUp(const MouseEvent&)override{if(active){active->endChangeGesture();active=nullptr;}}
    void mouseDrag(const MouseEvent& e)override{
      auto& f=owner.fx;
      int id=depth?SpaceFX::Depth:SpaceFX::TimeMs;
      if(!active)return;
      auto* p=f.params[id];float t=jlimit(0.f,1.f,float(e.x-12)/jmax(1,getWidth()-24));
      p->setValueNotifyingHost(t);
    }
  } field{*this};
  Slider dial[8];
  ComboBox bank,mode,division,appearance;
  TextButton save{"Save"},bypass{"Bypass"},sync{"Sync"};
  TextButton more{"More"};
  bool advancedPage=false;
  Array<File> files;
  std::vector<std::unique_ptr<SliderParameterAttachment>> sliders;
  std::unique_ptr<ComboBoxParameterAttachment> style,grid;
  std::vector<std::unique_ptr<SliderParameterAttachment>> extraLinks;
  std::unique_ptr<ComboBoxParameterAttachment> roomLink,engineLink;
  std::unique_ptr<ButtonParameterAttachment> power,clock;
  explicit SpaceView(SpaceFX& f):AudioProcessorEditor(f),fx(f),skin(f.delay?11:10,f.delay?2:10){
    if(fx.delay){
      int n=0;if(auto* data=BinaryData::getNamedResource("CrownDelayFace_png",n))
        skin.faceImage=ImageFileFormat::loadFrom(data,n);
      for(int i=SpaceFX::Wear;i<SpaceFX::Count;++i){
        auto& d=extraDial[i];addAndMakeVisible(d);assetDial(d);
        d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        d.setTextValueSuffix(fx.params[i]->getLabel());d.setMouseDragSensitivity(600);
        extraLinks.push_back(std::make_unique<SliderParameterAttachment>(*fx.params[i],d));
      }
      static const char* labels[]={"Tape","Analog","Modern","Clean"};
      for(int i=0;i<4;++i){
        auto& b=delayButtons[i];addAndMakeVisible(b);
        b.configure(skin.source,{48,187,204,39},{48,233,204,39},labels[i]);
        b.layeredSurface=true;b.accent=skin.glow();
        b.action=[this,i]{auto* p=fx.params[SpaceFX::DelayMode];p->beginChangeGesture();
          p->setValueNotifyingHost(p->convertTo0to1(float(i+1)));p->endChangeGesture();};
      }
      for(int i=0;i<2;++i)sectionPower[i].setSelected(fx.value(i?SpaceFX::Saturation:SpaceFX::DelayDepth)>0);
      constexpr int ids[]={SpaceFX::Saturation,SpaceFX::Wear,SpaceFX::Flutter};
      for(int i=0;i<3;++i){
        auto& b=characterButtons[i];addAndMakeVisible(b);
        b.configure(skin.source,{1367,190,140,37},{1367,242,140,37},
          StringArray{"Saturation","Wear","Wow & Flutter"}[i]);
        b.layeredSurface=true;b.accent=skin.glow();
        b.action=[this,i]{
          constexpr int keys[]={SpaceFX::Saturation,SpaceFX::Wear,SpaceFX::Flutter};
          auto* p=fx.params[keys[i]];float v=fx.value(keys[i]);
          if(v>0)characterValues[i]=v;
          p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v>0?0:characterValues[i]));p->endChangeGesture();
        };
      }
      for(int i=0;i<2;++i){
        auto& b=sectionPower[i];addAndMakeVisible(b);auto art=i?Rectangle<int>(1130,647,53,50):Rectangle<int>(48,647,52,50);
        b.configure(skin.source,art,art,"â»");b.layeredSurface=true;b.keepOriginal=true;b.dimWhenOff=true;
        b.action=[this,i]{int id=i?SpaceFX::Saturation:SpaceFX::DelayDepth;auto* p=fx.params[id];
          float v=fx.value(id);if(v>0)sectionLevels[i]=v;
          p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v>0?0:sectionLevels[i]));p->endChangeGesture();};
      }
      addAndMakeVisible(delayModeBox);delayModeBox.addItemList(fx.params[SpaceFX::DelayMode]->getAllValueStrings(),1);
      delayModeLink=std::make_unique<ComboBoxParameterAttachment>(*fx.params[SpaceFX::DelayMode],delayModeBox);
      addAndMakeVisible(modDepthMirror);assetDial(modDepthMirror);
      modDepthMirror.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      modDepthMirror.setMouseDragSensitivity(600);modDepthMirror.setTextValueSuffix(" %");
      modDepthLink=std::make_unique<SliderParameterAttachment>(*fx.params[SpaceFX::DelayDepth],modDepthMirror);
    }
    if(!fx.delay){
      addAndMakeVisible(pagePanel);
      int n=0;if(auto* data=BinaryData::getNamedResource("CrownReverbFace_png",n))
        skin.faceImage=ImageFileFormat::loadFrom(data,n);
      addAndMakeVisible(roomPicture);
      constexpr int order[]={1,0,2,3,4};
      for(int i=0;i<5;++i){
        auto& b=roomButtons[i];addAndMakeVisible(b);
        static constexpr const char* labels[]={"Hall","Room","Plate","Chamber","Ambience"};
        b.configure(skin.source,{44,555,205,38},{44,597,205,38},labels[i]);
        b.useOriginalArt({44,555+i*42,205,38});b.offArt={44,597,205,38};
        b.useReferenceStates=false;b.cleanSurface=false;b.layeredSurface=true;b.hasIcon=true;b.accent=skin.glow();
        b.action=[this,i]{constexpr int map[]={1,0,2,3,4};selectRoom(map[i]);};
        auto& tab=roomPages[i];addAndMakeVisible(tab);
        auto art=Rectangle<int>(354+i*174,484,157,43);
        tab.configure(skin.source,{354,484,157,43},{528,484,157,43},StringArray{"Space","Color","EQ","Mod","Advanced"}[i]);
        tab.useOriginalArt(art);
        tab.layeredSurface=true;tab.accent=skin.glow();
        tab.action=[this,i]{if(i==4){more.onClick();return;}roomPage=i;resized();repaint();};
      }
      for(int i=SpaceFX::Diffusion;i<SpaceFX::DelayMode;++i){
        auto& d=extraDial[i];addAndMakeVisible(d);assetDial(d);
        d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        d.setTextBoxStyle(Slider::TextBoxBelow,false,90,17);
        d.setTextValueSuffix(fx.params[i]->getLabel());d.setMouseDragSensitivity(600);
        extraLinks.push_back(std::make_unique<SliderParameterAttachment>(*fx.params[i],d));
      }
      addAndMakeVisible(roomType);addAndMakeVisible(roomEngine);
      for(int i=0;i<2;++i){
        auto& b=dryWet[i];addAndMakeVisible(b);
        auto art=Rectangle<int>(1203+i*123,686,122,40);
        b.configure(skin.source,{1326,686,122,40},{1203,686,122,40},i?"Wet":"Dry");b.useOriginalArt(art);
        b.layeredSurface=true;b.accent=skin.glow();
        b.action=[this,i]{auto* p=fx.params[SpaceFX::Mix];p->beginChangeGesture();
          p->setValueNotifyingHost(i?1.f:0.f);p->endChangeGesture();};
      }
      roomType.addItemList(fx.params[SpaceFX::RoomType]->getAllValueStrings(),1);
      roomEngine.addItemList(fx.params[SpaceFX::ReverbEngine]->getAllValueStrings(),1);
      roomLink=std::make_unique<ComboBoxParameterAttachment>(*fx.params[SpaceFX::RoomType],roomType);
      engineLink=std::make_unique<ComboBoxParameterAttachment>(*fx.params[SpaceFX::ReverbEngine],roomEngine);
      syncRooms();
    }
    skin.dialSource=skin.source;
    int cleanSize=0;
    const char* cleanKey=fx.delay?"CrownArtClean02_png":"CrownArtClean10_png";
    if(auto* data=BinaryData::getNamedResource(cleanKey,cleanSize))
      skin.faceImage=ImageFileFormat::loadFrom(data,cleanSize);
    skin.configure(fx.getName());setLookAndFeel(&skin);
    addAndMakeVisible(appearance);KksTheme::bind(appearance,Suite::pref(fx.getName()),0,[this]{
      skin.configure(fx.getName());sendLookAndFeelChange();repaint();});
    for(int i=0;i<8;++i){
      auto& s=dial[i];addAndMakeVisible(s);assetDial(s);s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      s.setTextBoxStyle(Slider::TextBoxBelow,false,104,23);
      s.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
      sliders.emplace_back(std::make_unique<SliderParameterAttachment>(*fx.params[i],s));
      // Time and filter controls already have skewed parameter curves.
      s.setMouseDragSensitivity(i==SpaceFX::TimeMs?700:600);
      s.setNumDecimalPlacesToDisplay(2);s.setTextValueSuffix(fx.params[i]->getLabel());
    }
    if(fx.delay)dial[0].onDragStart=[this]{
      auto* p=fx.params[SpaceFX::Sync];
      if(fx.value(SpaceFX::Sync)>.5f){p->beginChangeGesture();p->setValueNotifyingHost(0);p->endChangeGesture();}
    };
    addAndMakeVisible(faceHeader);addAndMakeVisible(field);addAndMakeVisible(bank);addAndMakeVisible(save);addAndMakeVisible(bypass);
    addAndMakeVisible(more);more.setTooltip("Advanced settings");more.onClick=[this]{
      advancedPage=!advancedPage;skin.showArt=!advancedPage;
      more.setButtonText(advancedPage?"Back":"More");resized();repaint();
    };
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
      sync.onStateChange=[this]{enableControls();};mode.onChange=[this]{enableControls();};
      division.onChange=[this]{if(!advancedPage){auto* p=fx.params[SpaceFX::Sync];p->setValueNotifyingHost(1);}};enableControls();
    }
    refresh();
    bank.onChange=[this]{
      int i=bank.getSelectedId();
      if(i>=1&&i<=(fx.delay?3:5)){fx.factory(i-1);faceHeader.repaint();}
      else if(isPositiveAndBelow(i-100,files.size())){
        auto x=XmlDocument::parse(files[i-100]);if(!x||!fx.restore(*x))bank.setText("Invalid preset",dontSendNotification);
      }
    };
    save.onClick=[this]{CrownStore::ask(this,[s=SafePointer<SpaceView>(this)](String name){
      if(!s)return;
      auto x=s->fx.snapshot();bool ok=CrownStore::save(s->fx.getName(),name,x);
      s->refresh();s->bank.setText(ok?"Preset saved":"Save failed",dontSendNotification);
    });};
    setResizable(true,true);int h=roundToInt(768.*skin.sourceHeight/1536.);
    setResizeLimits(640,roundToInt(640.*skin.sourceHeight/1536.),1100,roundToInt(1100.*skin.sourceHeight/1536.));
    getConstrainer()->setFixedAspectRatio(1536./skin.sourceHeight);setSize(768,h);startTimerHz(20);
    visualFrames=VBlankAttachment(this,[this](double time){
      if(!isShowing()||time-lastVisualTime<.0075)return;
      lastVisualTime=time;
      if(!fx.delay){
        int head=fx.wetHead.load(std::memory_order_relaxed);
        if(head!=lastWetHead){lastWetHead=head;field.repaint();}
      }
    });
  }
  VBlankAttachment visualFrames;
  double lastVisualTime=0;
  int lastWetHead=-1;
  ~SpaceView()override{visualFrames={};stopTimer();setLookAndFeel(nullptr);}
  int themeTick=0;String lastTheme;void timerCallback()override{

    if(++themeTick>=10){themeTick=0;auto file=Suite::pref(fx.getName());
      String key=String(Suite::read("KingKStudio DAW",0))+"/"+String(int(KksTheme::mode(file)))+"/"+String(KksTheme::own(file,0));
      if(key!=lastTheme){lastTheme=key;skin.configure(fx.getName());sendLookAndFeelChange();}}
    field.repaint();if(!fx.delay){syncRooms();roomPicture.repaint();pagePanel.repaint();repaint();}else{
      for(int i=0;i<2;++i)sectionPower[i].setSelected(fx.value(i?SpaceFX::Saturation:SpaceFX::DelayDepth)>0);
      for(int i=0;i<4;++i)delayButtons[i].setSelected(int(fx.value(SpaceFX::DelayMode))==i+1);
      constexpr int ids[]={SpaceFX::Saturation,SpaceFX::Wear,SpaceFX::Flutter};
      for(int i=0;i<3;++i)characterButtons[i].setSelected(fx.value(ids[i])>0);
      repaint();
    }}
  void enableControls(){dial[0].setEnabled(!sync.getToggleState());division.setEnabled(true);dial[3].setEnabled(true);}
  void refresh(){
    bank.clear(dontSendNotification);bank.setTextWhenNothingSelected("Presets");bank.addItemList(fx.names(),1);
    files=CrownStore::files(fx.getName());if(!files.isEmpty())bank.addSectionHeading("My presets");
    int i=100;for(auto& f:files)bank.addItem(f.getFileNameWithoutExtension(),i++);
    if(!bank.getSelectedId())bank.setSelectedId(1,dontSendNotification);
  }

  Component* control(int id,bool) {
    if(id>=0&&id<8)return &dial[id];
    if(id==SpaceFX::Mode)return &mode;
    if(id==SpaceFX::Sync&&fx.delay)return &sync;
    if(id==SpaceFX::Division&&fx.delay)return &division;
    return nullptr;
  }
  int advancedId(int i)const{return i<8?i:i+1;}
  void layoutReverb(Rectangle<int> r){
    auto box=[&](int x,int y,int w,int h){return skin.box(x,y,w,h,r);};
    auto dialAt=[&](Slider& s,int x,int y,int rad,float angle){
      auto& props=s.getProperties();props.set("assetDial",true);props.set("assetLinear",false);props.set("layeredDial",true);props.set("dialRatio",float(rad)/float(rad+8));
      props.set("artX",x);props.set("artY",y);props.set("artR",rad);props.set("artAngle",angle);
      s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::NoTextBox,false,0,0);
      s.setBounds(box(x-rad-8,y-rad-8,2*(rad+8),2*(rad+8)));s.setVisible(true);
    };
    roomPicture.setBounds(box(360,110,690,317));roomPicture.setVisible(true);
    field.setBounds(box(1100,106,404,150));field.setVisible(true);
    bank.setVisible(false);save.setVisible(false);bypass.setVisible(false);more.setVisible(false);
    faceHeader.setBounds(skin.box(0,0,1536,90,r));faceHeader.setVisible(true);faceHeader.repaint();
    dialAt(dial[1],177,258,116,.84f);dialAt(dial[3],1156,368,42,-1.62f);
    dialAt(extraDial[SpaceFX::Diffusion],1302,368,42,-.66f);
    dialAt(extraDial[SpaceFX::Width],1448,368,42,-.04f);
    for(int i=0;i<5;++i){
      roomPages[i].setBounds(box(354+i*174,484,157,43));roomPages[i].setVisible(true);
      roomPages[i].setSelected(i==roomPage);
    }
    if(roomPage==0){
      for(int i=0;i<5;++i){roomButtons[i].setBounds(box(44,555+i*42,205,38));roomButtons[i].setVisible(true);}
      dialAt(dial[0],376,652,43,0);dialAt(dial[2],542,652,43,0);
      dialAt(extraDial[SpaceFX::Early],710,652,43,0);
      dialAt(extraDial[SpaceFX::Bass],892,652,43,0);
      dialAt(extraDial[SpaceFX::Treble],1050,652,43,-.08f);
      dial[6].setSliderStyle(Slider::LinearHorizontal);dial[6].getProperties().set("assetLinear",true);dial[6].getProperties().set("layeredDial",true);
      dial[6].setTextBoxStyle(Slider::NoTextBox,false,0,0);
      dial[6].setBounds(box(1165,620,229,29));dial[6].setVisible(true);
      for(int i=0;i<2;++i){dryWet[i].setBounds(box(1203+i*123,686,122,40));dryWet[i].setVisible(true);}
    }else if(roomPage==1){
      dialAt(extraDial[SpaceFX::Bass],710,650,43,0);
      dialAt(extraDial[SpaceFX::Treble],892,650,43,0);
    }else if(roomPage==2){
      dialAt(dial[4],710,650,43,0);dialAt(dial[5],892,650,43,0);
    }else{
      dialAt(extraDial[SpaceFX::ModRate],710,650,43,0);
      dialAt(extraDial[SpaceFX::ModDepth],892,650,43,0);
    }
    syncRooms();
    pagePanel.setBounds(box(20,540,1496,240));pagePanel.setVisible(roomPage!=0);pagePanel.toBack();
  }
  void layoutDelay(Rectangle<int> r){
    auto box=[&](int x,int y,int w,int h){return skin.box(x,y,w,h,r);};
    auto dialAt=[&](Slider& s,int x,int y,int rad,float angle){
      auto& p=s.getProperties();p.set("assetDial",true);p.set("assetLinear",false);p.set("layeredDial",true);p.set("dialRatio",float(rad)/float(rad+8));
      p.set("artX",x);p.set("artY",y);p.set("artR",rad);p.set("artAngle",angle);
      s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::NoTextBox,false,0,0);
      s.setBounds(box(x-rad-8,y-rad-8,2*(rad+8),2*(rad+8)));s.setVisible(true);
    };
    bank.setVisible(false);save.setVisible(false);bypass.setVisible(false);more.setVisible(false);
    faceHeader.setBounds(skin.box(0,0,1536,90,r));faceHeader.setVisible(true);faceHeader.repaint();
    dial[0].setEnabled(true);
    field.setBounds(box(309,133,860,217));field.setVisible(true);
    constexpr int xs[]={229,445,661,879,1094,1310};
    constexpr float angles[]={1.1f,-.74f,-1.12f,.18f,-1.66f,-2.3f};
    Slider* main[]={&dial[0],&dial[1],&dial[6],&extraDial[SpaceFX::DelayTone],
                    &extraDial[SpaceFX::DelayDepth],&extraDial[SpaceFX::DelayWidth]};
    for(int i=0;i<6;++i)dialAt(*main[i],xs[i],483,55,angles[i]);
    dialAt(dial[3],1287,245,56,0);
    dialAt(extraDial[SpaceFX::DelayRate],183,685,28,0);
    dialAt(modDepthMirror,335,685,28,0);
    dialAt(dial[4],515,686,31,-.02f);dialAt(dial[5],1039,686,31,1.02f);
    auto& sat=extraDial[SpaceFX::Saturation];sat.getProperties().set("assetLinear",true);sat.getProperties().set("layeredDial",true);
    sat.setSliderStyle(Slider::LinearHorizontal);sat.setTextBoxStyle(Slider::NoTextBox,false,0,0);
    sat.setBounds(box(1204,671,199,42));sat.setVisible(true);
    for(int i=0;i<4;++i){auto& b=delayButtons[i];b.setBounds(box(48,187+46*i,204,39));
      b.setSelected(int(fx.value(SpaceFX::DelayMode))==i+1);b.setVisible(true);}
    constexpr int ids[]={SpaceFX::Saturation,SpaceFX::Wear,SpaceFX::Flutter};
    for(int i=0;i<3;++i){auto& b=characterButtons[i];b.setBounds(box(1367,190+55*i,140,37));
      b.setSelected(fx.value(ids[i])>0);b.setVisible(true);}
    for(int i=0;i<2;++i){auto& b=sectionPower[i];b.setBounds(i?box(1130,647,53,50):box(48,647,52,50));
      b.setSelected(fx.value(i?SpaceFX::Saturation:SpaceFX::DelayDepth)>0);b.setVisible(true);}
    division.setBounds(box(1000,135,165,32));division.setVisible(true);division.setEnabled(true);
  }
  void resized()override{
    auto r=getLocalBounds();if(r.isEmpty())return;
    for(auto& d:dial)d.setVisible(false);
    mode.setVisible(false);sync.setVisible(false);division.setVisible(false);
    appearance.setVisible(advancedPage);field.setVisible(!advancedPage);
    faceHeader.setVisible(false);roomPicture.setVisible(false);pagePanel.setVisible(false);roomType.setVisible(false);roomEngine.setVisible(false);
    for(auto& d:extraDial)d.setVisible(false);
    for(auto& b:roomButtons)b.setVisible(false);
    for(auto& b:roomPages)b.setVisible(false);
    for(auto& b:dryWet)b.setVisible(false);
    for(auto& b:delayButtons)b.setVisible(false);
    for(auto& b:characterButtons)b.setVisible(false);
    for(auto& b:sectionPower)b.setVisible(false);
    modDepthMirror.setVisible(false);delayModeBox.setVisible(false);
    if(advancedPage){
      if(!fx.delay){
        for(int i=0;i<8;++i)dial[i].setTextBoxStyle(Slider::TextBoxBelow,false,90,17);
        for(auto& d:extraDial)d.setTextBoxStyle(Slider::TextBoxBelow,false,90,17);
      }
      skin.advancedHeader(r,bank,save,bypass,more,appearance);
      if(fx.delay)skin.advanced(r,19,[this](int i,bool d)->Component*{
        if(i<11)return control(advancedId(i),d);
        int id=SpaceFX::DelayMode+i-11;
        return id==SpaceFX::DelayMode?static_cast<Component*>(&delayModeBox):static_cast<Component*>(&extraDial[id]);
      },[this](int i){return fx.params[i<11?advancedId(i):SpaceFX::DelayMode+i-11]->getName(30);});
      else skin.advanced(r,18,[this](int i,bool d)->Component*{
        int id=i<8?i:i==8?SpaceFX::Mode:i+3;
        if(id==SpaceFX::Mode)return &mode;
        if(id==SpaceFX::RoomType)return &roomType;
        if(id==SpaceFX::ReverbEngine)return &roomEngine;
        if(id>=SpaceFX::Diffusion)return &extraDial[id];
        return control(id,d);
      },[this](int i){return fx.params[i<8?i:i==8?SpaceFX::Mode:i+3]->getName(30);});
    }else if(!fx.delay){
      skin.captions.clear();layoutReverb(r);
    }else if(fx.delay){
      skin.captions.clear();layoutDelay(r);
    }else{
      bank.setVisible(false);save.setVisible(false);bypass.setVisible(false);more.setVisible(false);
    faceHeader.setBounds(skin.box(0,0,1536,90,r));faceHeader.setVisible(true);faceHeader.repaint();
      skin.primary(r,[this](int i,bool d){return control(i,d);},
        [this](int i){return fx.params[i]->getName(30);});
      field.setBounds(skin.box(skin.layout["s"],r));
    }
  }
  void paint(Graphics& g)override{
    if(advancedPage)skin.face(g,getLocalBounds().toFloat());
    else skin.drawFace(g,getLocalBounds());
    skin.drawCaptions(g);
    if(!advancedPage&&!fx.delay){
      Graphics::ScopedSaveState state(g);
      g.addTransform(AffineTransform::scale(getWidth()/1536.f,getHeight()/float(skin.sourceHeight)));
      auto readout=[&](Rectangle<int> r,int id){
        g.setColour(Colour(0xffd9e6e4));g.setFont(Font("Segoe UI",19.f,Font::plain));
        g.drawText(String(fx.value(id),id==SpaceFX::Depth?2:1)+fx.params[id]->getLabel(),r,Justification::centred);
      };
      readout({106,414,144,41},SpaceFX::Depth);
      if(roomPage==0){
        readout({329,709,97,42},SpaceFX::TimeMs);
        readout({496,709,97,42},SpaceFX::Shape);
        readout({661,709,99,42},SpaceFX::Early);
        readout({847,721,98,40},SpaceFX::Bass);
        readout({1000,721,99,40},SpaceFX::Treble);
        readout({1400,608,99,49},SpaceFX::Mix);
      }else{
        g.setColour(Colour(0xff101c1d));g.fillRect(25,543,1485,244);
        g.setColour(Colour(0xffd9e6e4));g.setFont(Font("Segoe UI",20.f,Font::bold));
        String a=roomPage==1?"Bass":roomPage==2?"Low cut":"Modulation rate";
        String b=roomPage==1?"Treble":roomPage==2?"High cut":"Modulation depth";
        g.drawText(a,620,563,180,32,Justification::centred);
        g.drawText(b,800,563,185,32,Justification::centred);
      }
    }
    if(!advancedPage&&fx.delay){
      Graphics::ScopedSaveState state(g);
      g.addTransform(AffineTransform::scale(getWidth()/1536.f,getHeight()/float(skin.sourceHeight)));
      auto readout=[&](Rectangle<int> box,int id,int decimals){
        g.setColour(Colour(0xffd8c8b5));g.setFont(Font("Segoe UI",19.f,Font::plain));
        g.drawText(String(fx.value(id),decimals)+fx.params[id]->getLabel(),box,Justification::centred);
      };
      constexpr int ids[]={SpaceFX::TimeMs,SpaceFX::Depth,SpaceFX::Mix,SpaceFX::DelayTone,SpaceFX::DelayDepth,SpaceFX::DelayWidth};
      constexpr int xs[]={172,390,607,824,1040,1255};
      for(int i=0;i<6;++i){
        if(i==0&&fx.value(SpaceFX::Sync)>.5f){g.setColour(Colour(0xffd8c8b5));g.setFont(Font("Segoe UI",19.f,Font::plain));
          g.drawText(division.getText(),xs[i],547,115,37,Justification::centred);}
        else readout({xs[i],547,115,37},ids[i],i==0?1:0);
      }
      readout({1237,310,102,36},SpaceFX::Tone,0);
      readout({135,717,96,36},SpaceFX::DelayRate,2);
      readout({287,717,96,36},SpaceFX::DelayDepth,0);
      readout({467,717,96,36},SpaceFX::Low,0);
      readout({992,717,96,36},SpaceFX::High,0);
      readout({1411,671,80,42},SpaceFX::Saturation,0);
      // Magnitude of the same two one-pole filters used in the delay path.
      auto plot=Rectangle<float>(591,650,369,80);
      float rate=float(fx.rate);
      float lo=1-std::exp(-6.2831853f*jmin(fx.value(SpaceFX::Low),rate*.47f)/rate);
      float hi=1-std::exp(-6.2831853f*jmin(fx.value(SpaceFX::High),rate*.47f)/rate);
      Path curve;
      for(int x=0;x<int(plot.getWidth());++x){
        float hz=20*std::pow(1000.f,x/plot.getWidth());
        auto z=std::polar(1.f,-6.2831853f*hz/rate);
        auto response=(hi/(1.f-(1-hi)*z))*
          ((1-lo)*(1.f-z)/(1.f-(1-lo)*z));
        float db=Decibels::gainToDecibels(std::abs(response),-36.f);
        float y=plot.getY()+jlimit(0.f,1.f,-db/36.f)*plot.getHeight();
        if(x==0)curve.startNewSubPath(plot.getX(),y);else curve.lineTo(plot.getX()+x,y);
      }
      skin.fillUnder(g,curve,plot.getBottom(),plot,.20f);
      g.setColour(Colour(0xffd69a5c));g.strokePath(curve,PathStrokeType(1.7f));
    }
  }
};
inline AudioProcessorEditor* SpaceFX::createEditor(){return new SpaceView(*this);}
}

#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace Vox;
#include <cmath>

KingKVoxAudioProcessor::KingKVoxAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "KINGKVOX_STATE", createParameterLayout())
{
    for(auto* param:getParameters())if(auto* id=dynamic_cast<AudioProcessorParameterWithID*>(param))
        ports.emplace(id->paramID.toStdString(),parameters.getRawParameterValue(id->paramID));
    for(int i=0;i<12;++i)notePorts[i]=parameters.getRawParameterValue(maskKey(i));
    defaults=parameters.copyState().createCopy();
    startTimerHz(25);
}

juce::AudioProcessorValueTreeState::ParameterLayout KingKVoxAudioProcessor::createParameterLayout()
{
    using Float = juce::AudioParameterFloat;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<Float>(juce::ParameterID { "input", 1 }, "Input",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<Float>(juce::ParameterID { "drive", 1 }, "Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<Float>(juce::ParameterID { "output", 1 }, "Output",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    auto add = [&](const char* id, const char* name, float lo, float hi, float def)
    {
        layout.add (std::make_unique<Float>(juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (lo, hi, 0.1f), def));
    };
    add ("gate", "Gate dB", -80, 0, -80);
    add ("lowcut", "Low Cut Hz", 20, 300, 20);
    add ("comp", "Compression dB", -60, 0, 0);
    add ("ratio", "Ratio", 1, 10, 3);
    add ("delay", "Delay Mix %", 0, 100, 0);
    add ("time", "Delay ms", 50, 1000, 375);
    add ("feedback", "Feedback %", 0, 75, 25);
    add ("verb", "Reverb Mix %", 0, 100, 0);
    add ("room", "Room Size %", 0, 100, 45);
    add ("pitchStrength", "Pitch Strength", 0, 100, 0);
    add ("pitchSpeed", "Pitch Speed ms", 5, 200, 35);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID {"pitchKey", 1}, "Pitch Key", juce::StringArray {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID {"pitchScale", 1}, "Pitch Scale", juce::StringArray {"Chromatic","Major","Minor"}, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID {"pitchEnabled", 1}, "Pitch Correction Enabled", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID {"fxEnabled", 1}, "FX Enabled", true));

    auto toggle=[&](String id,String name,bool v=false){layout.add(std::make_unique<AudioParameterBool>(ParameterID{id,1},name,v));};
    auto choice=[&](String id,String name,StringArray options){layout.add(std::make_unique<AudioParameterChoice>(ParameterID{id,1},name,options,0));};
    for(int i=1;i<Count;i++)toggle(enable[i],String(names[i])+" enabled",i==Gate||i==Filters||i==Comp||i==ColourStage||i==Echo||i==Space);
    choice("mode","Pitch style",{"Natural","Hard tune"});
    add("human","Humanize",0,100,28);toggle("formant","Preserve formants",true);toggle("custom","Custom scale");
    for(int i=0;i<12;i++)toggle(maskKey(i),String("Allow ")+notes[i],true);
    add("gateAttack","Gate attack",.1,50,5);add("gateRelease","Gate release",10,800,100);add("gateRatio","Gate ratio",1,20,4);
    add("highcut","Low pass",1000,22000,22000);
    for(int i=0;i<3;i++){
        auto id=String(i+1);
        auto param=[&](String key,String title,float l,float h,float def,float step,float mid){
            NormalisableRange<float> r(l,h,step);if(mid>l)r.setSkewForCentre(mid);
            layout.add(std::make_unique<AudioParameterFloat>(ParameterID{key+id,1},title+" "+id,r,def));
        };
        param("freq","Frequency",30,18000,i==0?180:i==1?2200:8500,1,1000);
        param("gain","Band gain",-18,18,0,.1,0);
        param("q","Band Q",.2,10,1,.01,1.5);
    }
    choice("model","Compressor style",{"Classic","FET","Optical","VCA","Multiband"});
    add("attack","Attack",.1,120,10);add("release","Release",10,1200,100);
    add("knee","Soft knee",0,18,0);add("makeup","Makeup",-12,18,0);toggle("auto","Auto makeup");
    add("parallel","Compressor mix",0,100,100);
    add("sFreq","Sibilance Hz",2500,12500,6500);add("sThresh","Sibilance threshold",-60,0,-26);
    add("sDepth","Sibilance reduction",0,20,6);add("sRelease","Sibilance release",10,350,80);
    choice("sat","Character",{"Classic","Tube","Tape","Rupture"});
    add("colourMix","Colour mix",0,100,100);add("bias","Asymmetry",0,100,20);add("tone","Tone",0,100,65);
    add("double","Doubler mix",0,100,0);add("offset","Offset",8,55,22);add("spread","Detune",0,35,9);add("harmony","Harmony",-12,12,0);
    add("chorus","Chorus mix",0,100,0);add("rate","Mod rate",.1,6,.7f);add("depth","Mod depth",0,9,3);add("width","Width",0,200,100);
    choice("echoType","Delay mode",{"Stereo","Tape","Ping pong"});
    toggle("sync","Tempo sync");choice("division","Division",{"1/4","1/8","1/8 dot","1/8 triplet","1/16","1/2"});
    add("bpm","Fallback BPM",40,300,120);add("damping","Echo damping",0,100,30);
    choice("verbType","Space",{"Classic","Plate","Room","Hall","Atmosphere"});
    add("dark","Reverb damping",0,100,50);add("stereo","Reverb width",0,100,100);
    add("ceiling","Ceiling",-18,0,-1);add("limitRelease","Limiter release",10,800,90);add("boost","Limiter input",0,18,0);
    toggle("livePitch","Live pitch monitoring");
    add("rider","Vocal leveling",0,100,0);
    add("duckEcho","Delay ducking",0,100,0);
    add("duckRoom","Reverb ducking",0,100,0);
    add("aim","Level target dB",-36,-6,-15);add("rangeDB","Ride range dB",0,15,6);
    add("react","Response ms",5,300,45);add("quiet","Silence dB",-80,-25,-42);
    add("breath","Breath reduction dB",0,30,0);add("sense","Breath sensitivity",0,100,50);
    add("restoreMS","Breath recovery ms",10,500,110);
    add("denoise","Noise cut dB",0,30,0);add("floorDB","Noise floor dB",-90,-25,-58);
    toggle("learn","Learn floor");toggle("removed","Listen to reduction");
    add("echoStart","Delay threshold dB",-90,0,-90);add("echoIn","Delay attack ms",1,250,8);add("echoOut","Delay recovery ms",10,1500,220);
    add("roomStart","Room threshold dB",-90,0,-90);add("roomIn","Room attack ms",1,250,8);add("roomOut","Room recovery ms",10,1500,220);
    toggle("diatonic","Scale harmony");
    for(int i=0;i<2;++i){
      String suffix=String(i+1),name="Harmony "+suffix+" ";
      toggle("partOn"+suffix,name+"enabled");
      auto part=[&](String id,String label,float low,float high,float initial){
        add((id+suffix).toRawUTF8(),(name+label).toRawUTF8(),low,high,initial);
      };
      part("partInterval","interval",-12,12,i?-3:4);
      part("partGain","gain dB",-60,6,-12);
      part("partPan","pan",-100,100,i?45:-45);
      part("partDelay","delay ms",0,100,i?25:12);
      part("partFormant","formant semitones",-4,4,0);
    }
    return layout;
}

void Processor::set(const String& id,float v){
 if(auto* x=parameters.getParameter(id)){x->beginChangeGesture();x->setValueNotifyingHost(x->convertTo0to1(v));x->endChangeGesture();}
}
ValueTree Processor::snapshot(){
 auto state=parameters.copyState();phrase.save(state);
 for(int i=0;i<3;++i)state.setProperty("roomProfile"+String(i),profile[i].load(),nullptr);
 state.setProperty("rack",String::toHexString((int64)order.load()),nullptr);
 state.setProperty("version",2,nullptr);state.setProperty("recipe",current.load(),nullptr);return state;
}
bool Processor::restore(ValueTree state){
 if(!state.hasType(defaults.getType()))return false;
 auto result=defaults.createCopy();
 for(auto n:result){
    auto id=n["id"].toString();auto old=state.getChildWithProperty("id",id);
    if(old.isValid()&&old.hasProperty("value")&&std::isfinite(float(old["value"])))n.setProperty("value",old["value"],nullptr);
 }
 for(int i=0;i<3;++i){
   float v=state.getProperty("roomProfile"+String(i),0.f);
   profile[i]=std::isfinite(v)?jlimit(0.f,4.f,v):0.f;
 }
 phrase.load(state);parameters.replaceState(result);
 order=pack(unpack((uint64)state["rack"].toString().getHexValue64()));
 current=jlimit(-1,int(recipes().size())-1,int(state.getProperty("recipe",-1)));revision++;return true;
}
void Processor::getStateInformation(MemoryBlock& b){if(auto x=snapshot().createXml())copyXmlToBinary(*x,b);}
void Processor::setStateInformation(const void* d,int n){if(auto x=getXmlFromBinary(d,n))restore(ValueTree::fromXml(*x));}
void Processor::updateLatency(){
 int n=val("fxEnabled")&&val("pitchEnabled")&&val("pitchStrength")>.1f?centre():0;
 if(getLatencySamples()!=n)setLatencySamples(n);
}
void Processor::prepareToPlay(double sr,int block){
 clean={};vocalEnvelope=duckLevel[0]=duckLevel[1]=0;levelGain=1;
 duckAttack=1-std::exp(-1./(.008*sr));duckRelease=1-std::exp(-1./(.22*sr));
 rate=sr;tracker.prepare(sr);analysisRate=sr;
 dspLoad.reset(sr,jmax(1,block));
 currentTap=lastTap=originalMix=noteWarp=0;tapMix=1;
 pitchLine.prepare(int(sr*.08));dryLine.prepare(int(sr*.08));echoLine.prepare(int(sr*3.1));
 for(auto& r:modLine)r.prepare(int(sr*.12));
 harmonyRing.prepare(int(sr*.16));analysisCountdown=0;harmonySpan=0;
 for(auto& voice:harmonyParts)voice={};
 phase=voiced=0;period=float(sr/200);goal=ratio=1;lastNote=-1;activePitch=false;
 for(auto& b:bands)b={};
 for(auto a:{env,ess,bottom,top,modPhase,echoLP,tone})a[0]=a[1]=0;
 env[2]=essEnv=0;limitGain=1;
 dsp::ProcessSpec spec{sr,(uint32)jmax(block,1),(uint32)getTotalNumInputChannels()};
 gate.prepare(spec);gate.reset();highpass.prepare(spec);lowpass.prepare(spec);
 highpass.setType(dsp::StateVariableTPTFilterType::highpass);lowpass.setType(dsp::StateVariableTPTFilterType::lowpass);
 highpass.reset();lowpass.reset();reverb.setSampleRate(sr);reverb.reset();
 inGain.reset(sr,.008);outGain.reset(sr,.008);inGain.setCurrentAndTargetValue(db(val("input")));outGain.setCurrentAndTargetValue(db(val("output")));
 updateLatency();
}
void Processor::releaseResources(){}
bool Processor::isBusesLayoutSupported(const BusesLayout& l)const{
 auto in=l.getMainInputChannelSet();return in==l.getMainOutputChannelSet()&&(in==AudioChannelSet::mono()||in==AudioChannelSet::stereo());
}
void Processor::processBlockBypassed(Buffer& b,MidiBuffer&){
 resetHarmony();
 int n=getLatencySamples();if(!n||!dryLine.n)return;
 for(int i=0;i<b.getNumSamples();i++){for(int c=0;c<b.getNumChannels();c++){dryLine.push(c,b.getSample(c,i));b.setSample(c,i,dryLine.tap(c,float(n)));}dryLine.tick();}
}
void Processor::processBlock(Buffer& b,MidiBuffer& midi){
 ScopedNoDenormals no;int n=b.getNumSamples(),ch=b.getNumChannels();if(!n||!ch||!pitchLine.n)return;
 AudioProcessLoadMeasurer::ScopedTimer measured(dspLoad,n);
 float bpm=0;
 if(auto* play=getPlayHead())if(auto pos=play->getPosition())if(auto t=pos->getBpm();t&&std::isfinite(*t)&&*t>0)bpm=float(*t);
 if(auto* play=getPlayHead())if(auto pos=play->getPosition())if(auto t=pos->getTimeInSeconds())phrase.clock=pos->getIsPlaying()?*t:-1.;
 hostBpm=bpm;
 for(auto& m:reduction)m=0;
 if(val("fxEnabled")<.5f){processBlockBypassed(b,midi);inputPeak=outputPeak=b.getMagnitude(0,n);return;}
 inGain.setTargetValue(db(val("input")));outGain.setTargetValue(db(val("output")));
 for(int i=0;i<n;i++){
  float g=inGain.getNextValue();
  for(int c=0;c<ch;c++){float x=b.getSample(c,i);dryLine.push(c,x);b.setSample(c,i,x*g);}dryLine.tick();
 }
 inputPeak=b.getMagnitude(0,n);
 auto db=[](float d){return Decibels::decibelsToGain(d);};
 auto pole=[this](double ms){return float(-std::expm1(-1000./(rate*ms)));};
 for(int t=0;t<2;t++){
   trigger[t]=db(val(t?"roomStart":"echoStart"));rise[t]=pole(val(t?"roomIn":"echoIn"));fall[t]=pole(val(t?"roomOut":"echoOut"));
 }
 auto& z=clean;
 const bool learn=val("learn")>.5f,solo=val("removed")>.5f;
 if(learn&&!z.learning){z.learnCount=0;std::fill_n(z.noise,3,0.f);}
 if(!learn)for(int k=0;k<3;k++)z.noise[k]=profile[k].load();
 z.learning=learn;
 if(learn||solo||val("denoise")>0||val("breath")>0){
   const float cut=db(-val("denoise")),minGain=db(-val("breath")),floorAmp=db(val("floorDB"));
   const float lo=pole(.53),hi=pole(.047),smooth=pole(12),attack=pole(2),recover=pole(val("restoreMS")),ratioLimit=2.7f-.024f*val("sense");
   for(int i=0;i<n;i++){
     float bands[2][3]{};
     for(int c=0;c<ch;c++){
       float x=b.getSample(c,i);z.low[c]+=lo*(x-z.low[c]);z.mid[c]+=hi*(x-z.mid[c]);
       bands[c][0]=z.low[c];bands[c][1]=z.mid[c]-z.low[c];bands[c][2]=x-z.mid[c];
     }
     if(learn)z.learnCount=jmin(100000,z.learnCount+1);
     for(int k=0;k<3;k++){
       float peak=jmax(std::abs(bands[0][k]),std::abs(bands[1][k]));
       z.env[k]+=smooth*(peak-z.env[k]);
       if(learn)z.noise[k]+=(peak-z.noise[k])/float(z.learnCount);
       float ref=jmax(floorAmp,z.noise[k]*1.6f);
       float goalGain=learn||peak>8*ref?1.f:cut+(1-cut)*jlimit(0.f,1.f,(z.env[k]/ref-1)*.4f);
       z.gain[k]+=(goalGain>z.gain[k]?attack:smooth)*(goalGain-z.gain[k]);
     }
     bool airy=z.env[2]>ratioLimit*(z.env[0]+z.env[1]+floorAmp)&&z.env[2]<.06f&&z.env[2]>floorAmp;
     z.breath+=(airy?smooth:recover)*((airy?minGain:1.f)-z.breath);
     for(int c=0;c<ch;c++){
       float y=0;for(int k=0;k<3;k++)y+=bands[c][k]*z.gain[k];
       y*=z.breath;b.setSample(c,i,solo?b.getSample(c,i)-y:y);
     }
   }
 }
 float aim=db(val("aim")),span=db(val("rangeDB")),silence=db(val("quiet")),react=pole(val("react"));
 const float amount=val("rider")*.01f;
 if(amount>0)for(int i=0;i<n;i++){
   float peak=std::abs(b.getSample(0,i));if(ch==2)peak=jmax(peak,std::abs(b.getSample(1,i)));
   vocalEnvelope+=float((peak-vocalEnvelope)*(peak>vocalEnvelope?duckAttack:duckRelease));
   float desired=vocalEnvelope<silence?1.f:jlimit(1.f/span,span,aim/vocalEnvelope);
   levelGain+=float((desired-levelGain)*(desired<levelGain?react:react*.2f));
   for(int c=0;c<ch;c++)b.setSample(c,i,b.getSample(c,i)*(1+amount*(levelGain-1)));
 }
 if(learn)for(int k=0;k<3;k++)profile[k]=z.noise[k];
 if(val("doubleOn")<.5f)resetHarmony();
 auto chain=unpack(order.load());for(int id:chain)if(id==Pitch||val(enable[id])>.5f)stage(b,id);
 for(int i=0;i<n;i++){float g=outGain.getNextValue();for(int c=0;c<ch;c++)b.setSample(c,i,b.getSample(c,i)*g);}
 if(val("limitOn"))stage(b,Limit);
 if(phrase.clock>=0)phrase.clock+=n/rate;
 outputPeak=b.getMagnitude(0,n);
 unsigned at=analysisPosition.load(),sp=scopePosition.load();int stride=int(rate/3000);
 for(int i=0;i<n;i++){float x=b.getSample(0,i);analysis[at++&2047]=x;if(++scopeCounter>=unsigned(stride)){scope[sp++&255]=x;scopeCounter=0;}}
 scopePosition=sp;analysisPosition=at;
}
AudioProcessorEditor* Processor::createEditor(){return new KingKVoxAudioProcessorEditor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}

// Estimate a regularised, bandwidth-expanded all-pole vocal envelope.
// Transpose the residual and restore the original spectral envelope.
void Processor::Envelope::analyse(const Ring& ring,double sr){
 degree=jlimit(12,Max,int(sr/1500));
 double corr[Max+1]{},coef[Max+1]{},old[Max+1]{};
 int count=jmin(2048,int(sr*.022));
 double x[2048];
 for(int i=0;i<count;i++) x[i]=ring.tap(0,float(i+1))*(.5-.5*std::cos(6.283185307*i/count));
 for(int k=0;k<=degree;k++){
  double sum=0;
  for(int i=0;i<count-k;i++)sum+=x[i]*x[i+k];
  corr[k]=sum;
 }
 double error=corr[0]*1.00003+1e-8;
 for(int k=1;k<=degree;k++){
  double v=corr[k];for(int j=1;j<k;j++)v-=coef[j]*corr[k-j];
  double reflection=jlimit(-.995,.995,v/error);std::copy_n(coef,k,old);
  for(int j=1;j<k;j++)coef[j]=old[j]-reflection*old[k-j];
  coef[k]=reflection;error*=1-reflection*reflection;
 }
 for(int j=1;j<=degree;j++)a[j]=float(coef[j]*std::pow(.998,j));
}
float Processor::Envelope::sample(int c,float x,const Ring& r,float d,float f,float w,float){
 float y=x;auto* h=history[c];
 for(int k=1;k<=degree;k++){
  float past=w*r.tap(c,d+k)+(1-w)*r.tap(c,f+k);
  y+=a[k]*(h[k-1]-past);
 }
 if(!std::isfinite(y)||std::abs(y)>jmax(2.f,4*std::abs(x))){std::fill_n(h,Max,0.f);y=x;}
 for(int k=degree-1;k>0;k--)h[k]=h[k-1];h[0]=y;return y;
}
// Recover the excitation from the original delayed samples. Warp only the
// synthesis filter delays so the output pitch remains independent of formants.
float Processor::Envelope::warped(float x,const Ring& r,float d,float f,float w,float warp,int channel){
 auto* h=history[channel];float feedback=0,constant=0,scale=1;
 for(int k=1;k<=degree;++k){
   float past=w*r.tap(channel,d+k)+(1-w)*r.tap(channel,f+k);
   constant=h[k-1]+warp*constant;scale*=warp;
   x+=a[k]*(constant-past);feedback+=a[k]*scale;
 }
 float y=x/jmax(.01f,1-feedback);
 if(!std::isfinite(y)||std::abs(y)>4.f){std::fill_n(h,Max,0.f);return 0;}
 float stage=y;
 for(int j=0;j<degree;++j){
   float next=h[j]+warp*stage;
   h[j]=stage-warp*next;stage=next;
 }
 return y;
}
float Processor::interval(float steps,bool scaleAware)const{
 const float hz=detected.load();
 if(!scaleAware||hz<=0)return std::exp2(steps/12);
 int base=roundToInt(69+12*std::log2(hz/440.f)),dir=steps<0?-1:1;
 int scale=int(val("pitchScale")),key=int(val("pitchKey")),remaining=std::abs(roundToInt(steps));
 for(int delta=1;delta<=24&&remaining;delta++){
   int pc=(base+dir*delta+120)%12,d=(pc+12-key)%12;
   bool match=val("custom")>.5f?notePorts[pc]->load()>.5f:!scale||d==0||d==2||d==5||d==7||(scale==1?(d==4||d==9||d==11):(d==3||d==8||d==10));
   if(match&&!--remaining)return std::exp2(dir*delta/12.f);
 }
 return std::exp2(steps/12);
}
void Processor::voices(Buffer& b){
 struct Goal{float gain,pan,delay,step,warp;};
 Goal targetVoice[2]{};
 if(val("partOn1")<.5f&&val("partOn2")<.5f&&harmonyParts[0].gain==0&&harmonyParts[1].gain==0){
   resetHarmony();
   return;
 }
 const bool scaled=val("diatonic")>.5f;
 for(int j=0;j<2;++j){
   auto& dst=targetVoice[j];auto& v=harmonyParts[j];
   dst.gain=val(j?"partOn2":"partOn1")>.5f?Decibels::decibelsToGain(val(j?"partGain2":"partGain1"),-60.f):0;
   dst.pan=val(j?"partPan2":"partPan1")*.01f;
   dst.delay=1.f+float(rate*.001)*val(j?"partDelay2":"partDelay1");
   dst.step=interval(val(j?"partInterval2":"partInterval1"),scaled);
   float factor=std::exp2(val(j?"partFormant2":"partFormant1")/12.f);
   dst.warp=(factor-1)/(factor+1);
   if(v.gain==0){v.pan=dst.pan;v.delay=dst.delay;v.step=dst.step;v.warp=dst.warp;}
 }
 const int ch=b.getNumChannels();
 const float smooth=float(-std::expm1(-1./(.009*rate)));
 // Keep the two taps an integer number of fundamental periods apart on stable vowels.
 const float hz=detected.load();
 const float wantedSpan=hz>=55&&hz<=1200?float(2*rate*std::max(1,roundToInt(.016f*hz))/hz):float(.032*rate);
 if(!harmonySpan)harmonySpan=wantedSpan;
 for(int i=0;i<b.getNumSamples();++i){
   float input=ch==1?b.getSample(0,i):.5f*(b.getSample(0,i)+b.getSample(1,i));
   harmonySpan+=jlimit(-.04f,.04f,smooth*(wantedSpan-harmonySpan));
   const float span=harmonySpan;
   harmonyRing.push(0,input);
   bool analyse=--analysisCountdown<=0;
   if(analyse)analysisCountdown=roundToInt(rate*.012);
   for(int j=0;j<2;++j){
     auto& v=harmonyParts[j];auto& t=targetVoice[j];
     if(!t.gain&&!v.gain)continue;
     v.gain+=smooth*(t.gain-v.gain);v.pan+=smooth*(t.pan-v.pan);
     v.delay+=smooth*(t.delay-v.delay);v.step+=smooth*(t.step-v.step);v.warp+=smooth*(t.warp-v.warp);
     if(!t.gain&&v.gain<.00001f){v={};continue;}
     if(analyse)v.model.analyse(harmonyRing,rate);
     float w=.5f-.5f*std::cos(6.2831853f*v.phase);
     float d=v.delay+span*v.phase,f=v.delay+span*(v.phase<.5f?v.phase+.5f:v.phase-.5f);
     float y=w*harmonyRing.tap(0,d)+(1-w)*harmonyRing.tap(0,f);
     y=v.model.warped(y,harmonyRing,d,f,w,v.warp)*v.gain;
     for(int c=0;c<ch;++c)b.addSample(c,i,y*(ch==1?1.f:std::sqrt(.5f*(1+(c?v.pan:-v.pan)))));
     v.phase+=(1-v.step)/span;v.phase-=std::floor(v.phase);
   }
   harmonyRing.tick();
 }
}
void Processor::pitch(Buffer& b,bool on){
 const bool hard=val("mode")>.5f,custom=val("custom")>.5f,form=val("formant")>.5f;
 float strength=val("pitchStrength")*.01f,human=val("human")*.01f;
 int key=int(val("pitchKey")),scale=int(val("pitchScale")),mask=0;
 for(int i=0;i<12;i++)if(notePorts[i]->load())mask|=1<<i;
 float smooth=1-std::exp(-1.f/float(rate*val("pitchSpeed")*(hard?.00028:.001)));
 const bool manualEdits=phrase.apply&&!phrase.capture&&phrase.clock>=0;
 const bool compareDry=phrase.original;
 const float base=float(centre()),stepMix=float(1./(.003*rate));
 int prevIndex=-999;
 float warpGoal=0;
 if(on!=activePitch){currentTap=lastTap=originalMix=noteWarp=0;tapMix=1;activePitch=on;phase=voiced=0;ratio=goal=1;lastNote=-1;envelope={};}
 const float fade=1-std::exp(-1.f/float(.003*rate));
 for(int i=0;i<b.getNumSamples();i++){
  for(int c=0;c<b.getNumChannels();c++)pitchLine.push(c,b.getSample(c,i));
  if(phrase.capture)phrase.measure(b.getSample(0,i));
  if(tracker.feed(b.getSample(0,i))){
   double t=phrase.clock<0?-1.:phrase.clock+i/rate;
   phrase.write(t,tracker.hz>0?jlimit(1,127,roundToInt(69+12*std::log2(tracker.hz/440.))):0);
   detected=tracker.hz;confidence=tracker.confidence;goal=1;target=0;
   if(tracker.hz>0){
    float midi=69+12*std::log2(tracker.hz/440.f),distance=100,nearest=-1;
    for(int n=int(midi)-12;n<=int(midi)+12;n++){
     int pc=(n-key+120)%12;
     bool allowed=custom?(mask&(1<<(n%12)))!=0:scale==0||pc==0||pc==2||pc==5||pc==7||(scale==1?(pc==4||pc==9||pc==11):(pc==3||pc==8||pc==10));
     float delta=std::abs(midi-n)-(n==lastNote&&!hard?.11f:0.f);
     if(allowed&&delta<distance){distance=delta;nearest=float(n);}
    }
    if(t>=0&&phrase.apply&&!phrase.capture){
      int ix=phrase.position(t);
      if(auto manual=phrase.targetNote(ix,t);manual>=0)nearest=manual;
    }
    if(nearest>=0){
     target=440*std::exp2((nearest-69)/12);lastNote=nearest;
     float shift=nearest-midi,amount=hard?1.f:1.f-human*std::exp(-std::abs(shift)*4);
     goal=std::exp2(jlimit(-6.f,6.f,shift*strength*amount)/12);
    }
    if(on&&form)envelope.analyse(pitchLine,rate);
   }
  }
  if(on){
   // Read timing at the compensated output clock. Crossfade taps to avoid bending the vowel.
   int index=manualEdits?phrase.position(phrase.clock+(i-base)/rate):-1;
   if(index!=prevIndex){
     prevIndex=index;
     int code=phrase.isPositive(index)?phrase.expression[index].load():0;
     float offset=std::round(float(.001*rate*Phrase::timing(code)));
     if(currentTap!=offset){lastTap=currentTap;currentTap=offset;tapMix=0;}
     float factor=std::exp2(Phrase::formants(code)/12.f);warpGoal=(factor-1)/(factor+1);
   }
   tapMix=jmin(1.f,tapMix+stepMix);
   originalMix=jlimit(0.f,1.f,originalMix+(compareDry?stepMix:-stepMix));
   noteWarp+=fade*(warpGoal-noteWarp);
   bool valid=tracker.hz>0&&target.load()>0;
   voiced+=fade*((valid?1.f:0.f)-voiced);
   if(valid)period+=fade*(float(rate)/tracker.hz-period);
   ratio+=smooth*(goal-ratio);
   float window=jlimit(32.f,(base+jmin(0.f,currentTap))*1.95f,period*2);
   phase+=(1-ratio)/window;phase-=std::floor(phase);
   float w=.5f-.5f*std::cos(MathConstants<float>::twoPi*phase);
   float d=base+currentTap+(phase-.5f)*window,f=d+(phase<.5f?.5f:-.5f)*window;
   for(int c=0;c<b.getNumChannels();c++){
    float dry=pitchLine.tap(c,base+currentTap);
    float shifted=pitchLine.tap(c,d)*w+pitchLine.tap(c,f)*(1-w);
    if(form&&voiced>.001f)shifted=std::abs(noteWarp)>.00001f
      ?envelope.warped(shifted,pitchLine,d,f,w,noteWarp,c):envelope.sample(c,shifted,pitchLine,d,f,w,ratio);
    float out=dry+voiced*(shifted-dry);
    if(tapMix<1){
      float delta=lastTap-currentTap;
      float prior=pitchLine.tap(c,base+lastTap);
      float tuned=w*pitchLine.tap(c,d+delta)+(1-w)*pitchLine.tap(c,f+delta);
      out=tapMix*out+(1-tapMix)*(prior+voiced*(tuned-prior));
    }
    if(originalMix>0)out+=originalMix*(pitchLine.tap(c,base)-out);
    b.setSample(c,i,out);
   }
  }
  pitchLine.tick();
 }
}
void Processor::compress(Buffer& b){
 int model=int(val("model"));float threshold=val("comp");if(threshold>=-.1f)return;
 int parts=model==4?3:1;
 float slope=1-1.f/val("ratio"),mix=val("parallel")*.01f,knee=val("knee");
 float make=db(val("makeup")+(val("auto")?jmin(12.f,-threshold*slope*.4f):0.f));
 float attack=std::exp(-1.f/float(rate*.001*val("attack")*(model==1?.2:model==2?2.:1.)));
 float release=std::exp(-1.f/float(rate*.001*val("release")*(model==2?2.5:1.)));
 float lp=1-std::exp(float(-2*3.141593*250/rate)),hp=1-std::exp(float(-2*3.141593*3400/rate)),gr=0;
 for(int i=0;i<b.getNumSamples();i++){
  float x[3][2]{};
  for(int c=0;c<b.getNumChannels();c++){
   float v=b.getSample(c,i);x[0][c]=v;
   if(parts==3){
    bottom[c]+=lp*(v-bottom[c]);top[c]+=hp*(v-top[c]);
    x[0][c]=bottom[c];x[1][c]=top[c]-bottom[c];x[2][c]=v-top[c];
   }
  }
  float output[2]{};
  for(int k=0;k<parts;k++){
   float peak=jmax(std::abs(x[k][0]),std::abs(x[k][1]));
   if(model==2||model==3)peak*=peak;
   auto a=peak>env[k]?attack:release;env[k]=peak+a*(env[k]-peak);
   float over=level((model==2||model==3)?std::sqrt(jmax(0.f,env[k])):env[k])-threshold;
   float cut=(knee>0&&std::abs(over)<knee*.5f?std::pow(over+knee*.5f,2.f)/(2*knee):jmax(0.f,over))*slope;
   float g=db(-cut)*make;gr=jmax(gr,cut);
   for(int c=0;c<b.getNumChannels();c++){float wet=x[k][c]*g;if(model==1)wet=std::tanh(wet*1.35f)/1.35f;output[c]+=wet;}
  }
  for(int c=0;c<b.getNumChannels();c++)b.setSample(c,i,b.getSample(c,i)*(1-mix)+output[c]*mix);
 }
 reduction[0]=gr;
}
void Processor::stage(Buffer& b,int id){
 int n=b.getNumSamples(),ch=b.getNumChannels();
 dsp::AudioBlock<float> block(b);dsp::ProcessContextReplacing<float> ctx(block);
 if(id==Pitch){pitch(b,val("pitchEnabled")>.5f&&val("pitchStrength")>.1f);return;}
 if(id==Gate){if(val("gate")>-79.9f){gate.setThreshold(val("gate"));gate.setRatio(val("gateRatio"));gate.setAttack(val("gateAttack"));gate.setRelease(val("gateRelease"));gate.process(ctx);}return;}
 if(id==Filters){
  if(val("lowcut")>20.1f){highpass.setCutoffFrequency(val("lowcut"));highpass.process(ctx);}
  if(val("highcut")<21999){lowpass.setCutoffFrequency(jmin(float(.46*rate),val("highcut")));lowpass.process(ctx);}return;
 }
 if(id==EQ){
  for(int j=0;j<3;j++){
   const char* freq[]={"freq1","freq2","freq3"},*gain[]={"gain1","gain2","gain3"},*q[]={"q1","q2","q3"};
   auto& band=bands[j];band.tune(rate,val(freq[j]),val(gain[j]),val(q[j]));
   for(int c=0;c<ch;c++){auto x=b.getWritePointer(c);for(int i=0;i<n;i++)x[i]=band.run(x[i],c);}
  }return;
 }
 if(id==Comp){compress(b);return;}
 if(id==DeEss){
  float alpha=1-std::exp(float(-6.283185*val("sFreq")/rate)),rel=std::exp(float(-1000/(rate*val("sRelease")))),depth=val("sDepth"),t=val("sThresh"),gr=0;
  for(int i=0;i<n;i++){
   float peak=0;
   for(int c=0;c<ch;c++){float x=b.getSample(c,i);ess[c]+=alpha*(x-ess[c]);peak=jmax(peak,std::abs(x-ess[c]));}
   essEnv=jmax(essEnv*rel,peak);float cut=jlimit(0.f,depth,(level(essEnv)-t)*.85f);gr=jmax(gr,cut);
   for(int c=0;c<ch;c++)b.setSample(c,i,ess[c]+(b.getSample(c,i)-ess[c])*db(-cut));
  }
  reduction[1]=gr;return;
 }
 if(id==ColourStage){
  float amt=val("drive")*.01f;if(amt<.00001f)return;
  float g=1+9*amt,bias=val("bias")*.006f,mix=val("colourMix")*.01f;
  int model=int(val("sat"));float fc=1-std::exp(float(-6.283185*(1800+180*val("tone"))/rate));
  for(int c=0;c<ch;c++)for(int i=0;i<n;i++){
   float x=b.getSample(c,i),v=x*g+bias,y;
   if(model==0)y=std::tanh(x*g)/std::tanh(g);
   else{
    if(model==1)y=(std::tanh(v)-std::tanh(bias))/std::sqrt(g);
    else if(model==2)y=(std::atan(v)-std::atan(bias))/std::sqrt(g);
    else y=(jlimit(-1.f,1.f,3*x*g+bias)-bias)*.55f;
    tone[c]+=fc*(y-tone[c]);y=tone[c];
   }
   b.setSample(c,i,x+mix*(y-x));
  }return;
 }
 if(id==Limit){
  float g=db(val("boost")),ceiling=db(val("ceiling")),rel=std::exp(float(-1000/(rate*val("limitRelease")))),gr=0;
  for(int i=0;i<n;i++){
   float peak=0;for(int c=0;c<ch;c++)peak=jmax(peak,std::abs(b.getSample(c,i)*g));
   limitGain=jmin(ceiling/jmax(peak,1.e-8f),1-(1-limitGain)*rel);
   gr=jmax(gr,-level(limitGain));for(int c=0;c<ch;c++)b.setSample(c,i,b.getSample(c,i)*g*limitGain);
  }reduction[2]=gr;return;
 }
 ambience(b,id);
}
void Processor::ambience(Buffer& b,int id){
 int n=b.getNumSamples(),ch=b.getNumChannels();
 if(id==Echo){
  float depthDuck=val("duckEcho");
  float mix=val("delay")*.01f,fb=val("feedback")*.01f;int type=int(val("echoType"));
  float t=val("time")*.001f;constexpr float beats[]={1,.5f,.75f,1.f/3,.25f,2};
  if(val("sync"))t=60*beats[int(val("division"))]/(hostBpm>0?hostBpm.load():val("bpm"));
  float a=1-std::exp(float(-6.283185*(500+180*(100-val("damping")))/rate));
  for(int i=0;i<n;i++){
   float atten=duckGain(jmax(std::abs(b.getSample(0,i)),std::abs(b.getSample(ch-1,i))),0,depthDuck);
   float wet[2]{};
   for(int c=0;c<ch;c++){
    float x=echoLine.tap(c,t*float(rate));
    echoLP[c]+=a*(x-echoLP[c]);wet[c]=type==1?std::tanh(1.35f*echoLP[c]):echoLP[c];
   }
   for(int c=0;c<ch;c++){
    float x=b.getSample(c,i);bool ping=type==2&&ch==2;
    float feed=ping?(c==0?.5f*(x+b.getSample(1,i)):0.f):x;
    echoLine.push(c,feed+fb*wet[ping?1-c:c]);b.setSample(c,i,x+mix*(atten*wet[c]-x));
   }echoLine.tick();
  }return;
 }
 if(id==Space){
  float wet=val("verb")*.01f;if(wet<=.001f)return;
  int m=int(val("verbType"));Reverb::Parameters r;
  float size=val("room")*.01f,d=val("dark")*.01f;
  r.roomSize=m==0?size:m==1?.45f+.45f*size:m==2?.48f*size:m==3?.55f+.44f*size:.82f+.17f*size;
  r.damping=m==1?.45f*d:m==4?.45f+.54f*d:d;
  r.width=val("stereo")*.01f;r.wetLevel=wet;r.dryLevel=1-wet;
  reverb.setParameters(r);
  float strength=val("duckRoom");
  if(strength>0){
   for(int pos=0;pos<n;pos+=256){
    float direct[2][256];int size=jmin(256,n-pos);
    for(int c=0;c<ch;c++)FloatVectorOperations::copy(direct[c],b.getReadPointer(c,pos),size);
    if(ch==2)reverb.processStereo(b.getWritePointer(0,pos),b.getWritePointer(1,pos),size);else reverb.processMono(b.getWritePointer(0,pos),size);
    for(int i=0;i<size;i++){
      float atten=duckGain(jmax(std::abs(direct[0][i]),std::abs(direct[ch-1][i])),1,strength);
      for(int c=0;c<ch;c++){float dry=direct[c][i]*(1-wet)*2; b.setSample(c,pos+i,dry+atten*(b.getSample(c,pos+i)-dry));}
    }
   }
   return;
  }
  if(ch==2)reverb.processStereo(b.getWritePointer(0),b.getWritePointer(1),n);else reverb.processMono(b.getWritePointer(0),n);
  return;
 }
 bool chorus=id==Chorus;if(!chorus)voices(b);auto& ring=modLine[int(chorus)];auto& ph=modPhase[int(chorus)];
 float mix=val(chorus?"chorus":"double")*.01f,wide=val("width")*.01f;
 float base=val("offset")*.001f,depth=val("depth")*.001f,detune=val("spread")*.00009f;
 float shift=interval(val("harmony"),!chorus&&val("diatonic")>.5f),speed=val("rate");
 if(!mix&&(!chorus||wide==1))return;
 for(int i=0;i<n;i++){
  for(int c=0;c<ch;c++){
   float x=b.getSample(c,i),lfo=std::sin(6.283185f*(ph+(c?.5f:0.f))),y;
   ring.push(c,x);
   if(chorus)y=ring.tap(c,float(rate)*(.014f+depth*lfo));
   else{
    float offset=base+detune*lfo+(c?.005f:0.f);
    float a=ph<.5f?ph+.5f:ph-.5f,w=.5f-.5f*std::cos(6.283185f*ph);
    y=ring.tap(c,float(rate)*(offset+.028f*ph))*w+ring.tap(c,float(rate)*(offset+.028f*a))*(1-w);
   }
   b.setSample(c,i,x*(1-.65f*mix)+mix*y);
  }
  if(chorus&&ch==2){float left=b.getSample(0,i),right=b.getSample(1,i),side=(left-right)*.5f*wide,mid=.5f*(left+right);b.setSample(0,i,mid+side);b.setSample(1,i,mid-side);}
  ph+=float((chorus?speed:(shift==1?.29f:(1-shift)/.028f))/rate);ph-=std::floor(ph);ring.tick();
 }
}
#include "Recipes.h"

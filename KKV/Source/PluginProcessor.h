#pragma once
#include <JuceHeader.h>
#include <array>
#include <map>
#include <atomic>
#include <cmath>
namespace Vox {
using namespace juce;
enum Stage {Pitch, Gate, Filters, EQ, Comp, DeEss, ColourStage, Double, Chorus, Echo, Space, Limit, Count};
inline const char* names[]={"Pitch","Gate","Filters","Equalizer","Compressor","De-esser","Colour","Doubler","Chorus","Delay","Reverb","Limiter"};
inline const char* enable[]={"pitchEnabled","gateOn","filterOn","eqOn","compOn","essOn","colourOn","doubleOn","chorusOn","delayOn","verbOn","limitOn"};
inline const char* notes[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
inline String maskKey(int i){return "scaleNote"+String(i);}
inline File folder(){return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile(SystemStats::getEnvironmentVariable("KKV_PRIVATE_REVIEW","")=="1"?"KingKVox-01-Review":"KingKVox").getChildFile("Presets");}
inline float db(float v){return Decibels::decibelsToGain(v);}
inline float level(float v){return Decibels::gainToDecibels(v,-120.f);}
struct Peak {
 float b0=1,b1=0,b2=0,a1=0,a2=0,s[2][2]{};
 void tune(double sr,float hz,float gain,float q){
  double w=MathConstants<double>::twoPi*jmin(double(hz),.46*sr)/sr,A=std::pow(10.,gain/40.),alpha=std::sin(w)/(2*q),d=1+alpha/A;
  b0=float((1+alpha*A)/d);b1=a1=float(-2*std::cos(w)/d);b2=float((1-alpha*A)/d);a2=float((1-alpha/A)/d);
 }
 float run(float x,int c){auto z=s[c];float y=b0*x+z[0];z[0]=b1*x-a1*y+z[1];z[1]=b2*x-a2*y;return y;}
 double response(double sr,double hz)const{
  auto z=std::polar(1.,-MathConstants<double>::twoPi*hz/sr);
  return 20*std::log10(std::abs((double(b0)+double(b1)*z+double(b2)*z*z)/(1.+double(a1)*z+double(a2)*z*z)));
 }
};
struct Ring {
 AudioBuffer<float> data;int pos=0,n=0;
 void prepare(int len){n=len;data.setSize(2,len);clear();}
 void clear(){pos=0;data.clear();}
 float tap(int c,float delay)const{
  float k=pos-jlimit(1.f,float(n-2),delay);if(k<0)k+=n;int a=int(k);if(a>=n)a=0;
  auto x=data.getReadPointer(c);return x[a]+(k-int(k))*(x[a+1==n?0:a+1]-x[a]);
 }
 void push(int c,float x){data.setSample(c,pos,x);}
 void tick(){if(++pos==n)pos=0;}
};
struct F0 {
 std::array<float,1024> samples{};int pos=0,filled=0,div=4,sub=0,hop=0;float sum=0,hz=0,confidence=0,rate=12000,dc=0;
 void prepare(double sr){*this=F0();div=jmax(1,int(std::round(sr/12000)));rate=float(sr/div);}
 bool feed(float x){
  sum+=x;if(++sub<div)return false;
  float avg=sum/div;sum=0;sub=0;dc+=.012f*(avg-dc);samples[pos++&1023]=avg-dc;pos&=1023;
  filled=jmin(filled+1,1024);if(--hop>0)return false;hop=int(rate*.006);
  if(filled<512)return false;
  int low=int(rate/1050),high=jmin(240,int(rate/57));
  float a=0,b=0,best=0,lag=0;
  for(int k=low-1;k<=high+1;k++){
   float cross=0,p=0,q=0;
   for(int j=0;j<256;j++){
    auto i=pos-1-j;float u=samples[i&1023],v=samples[(i-k)&1023];
    cross+=u*v;p+=u*u;q+=v*v;
   }
   float score=p>.00015f&&q>.00015f?cross/std::sqrt(p*q):0;
   if(b>a&&b>=score&&b>.68f&&b>best+.045f){
    lag=float(k-1)+.5f*(a-score)/(a-2*b+score);best=b;
    if(best>.95f)break;
   }
   a=b;b=score;
  }
  confidence=best;hz=lag>0?rate/lag:0;return true;
 }
};
using Chain=std::array<int,Limit>;
inline Chain initial(){return {Pitch,Gate,Filters,EQ,Comp,DeEss,ColourStage,Double,Chorus,Echo,Space};}
inline uint64 pack(Chain a){uint64 v=0;for(int i=0;i<Limit;i++)v|=uint64(a[i])<<(4*i);return v;}
inline Chain unpack(uint64 bits){Chain a{};unsigned seen=0;for(int i=0;i<Limit;i++){int j=(bits>>(4*i))&15;if(j>=Limit||(seen&(1u<<j)))return initial();seen|=1u<<j;a[i]=j;}return a;}
struct Recipe{String name;std::vector<std::pair<String,float>> values;};
const std::vector<Recipe>& recipes();
}
class KingKVoxAudioProcessor final : public juce::AudioProcessor,private juce::Timer
{
public:
    KingKVoxAudioProcessor();
    ~KingKVoxAudioProcessor() override = default;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    juce::AudioProcessorValueTreeState parameters;
    std::array<std::atomic<float>, 256> scope {};
    std::atomic<unsigned> scopePosition { 0 };
    std::array<std::atomic<float>, 2048> analysis {};
    std::atomic<unsigned> analysisPosition { 0 };
    std::atomic<double> analysisRate { 44100.0 };
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

    std::atomic<float> detected{0},target{0},confidence{0},reduction[3]{},hostBpm{0};
    std::atomic<juce::uint64> order{Vox::pack(Vox::initial())};
    std::atomic<int> current{-1},revision{0};
    std::map<std::string,std::atomic<float>*,std::less<>> ports;
    std::atomic<float>* notePorts[12]{};
    float val(const char* id)const{return ports.find(id)->second->load(std::memory_order_relaxed);}
    float val(const juce::String& id) const {return parameters.getRawParameterValue(id)->load();}
    void set(const juce::String&,float);
    void factory(int);
    juce::ValueTree snapshot();
    bool restore(juce::ValueTree);
    void updateLatency();
    void timerCallback()override{updateLatency();}
    int centre()const{return int(std::round(rate*.016));}
    void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::ValueTree defaults;
    using Buffer=juce::AudioBuffer<float>;
    double rate=44100;
    Vox::F0 tracker;
    Vox::Ring pitchLine,echoLine,modLine[2],dryLine;
    Vox::Peak bands[3];
    juce::dsp::NoiseGate<float> gate;
    juce::dsp::StateVariableTPTFilter<float> highpass,lowpass;
    juce::Reverb reverb;
    float phase=0,ratio=1,goal=1,period=240,voiced=0,lastNote=-1;
    float env[3]{},ess[2]{},essEnv=0,limitGain=1,bottom[2]{},top[2]{},modPhase[2]{},echoLP[2]{},tone[2]{};
    juce::SmoothedValue<float> inGain,outGain;
    unsigned scopeCounter=0;
    bool activePitch=false;
    struct Envelope{
     static constexpr int Max=40;
     int degree=20;
     float a[Max+1]{},history[2][Max]{};
     void analyse(const Vox::Ring& ring,double sr);
     float sample(int c,float input,const Vox::Ring& ring,float pos,float other,float weight,float multiplier);
    } envelope;
    void pitch(Buffer&,bool);
    void stage(Buffer&,int);
    void compress(Buffer&);
    void ambience(Buffer&,int);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KingKVoxAudioProcessor)
};
using Processor=KingKVoxAudioProcessor;

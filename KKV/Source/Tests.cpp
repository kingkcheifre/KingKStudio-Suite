#ifndef JucePlugin_Name
#define JucePlugin_Name "KingKVox"
#endif
#include "PluginProcessor.h"
#include <cstdio>
#include "Suite.h"
#include "SuiteChecks.h"
using namespace Vox;
using Buf=AudioBuffer<float>;
int failures=0;
void require(bool good,String task){
 printf("%s %s\n",good?"OK":"FAIL",task.toRawUTF8());if(!good)failures++;fflush(stdout);
}
float rms(Buf& b){return b.getRMSLevel(0,b.getNumSamples()/2,b.getNumSamples()/2);}
double freq(Buf& b,double sr){
 auto x=b.getReadPointer(0);double first=-1,last=0;int count=0;
 for(int i=b.getNumSamples()/2;i<b.getNumSamples();i++)if(x[i-1]<=0&&x[i]>0){
  last=i-x[i]/(x[i]-x[i-1]);if(first<0)first=last;count++;
 }
 return count>1?sr*(count-1)/(last-first):0;
}
Buf tone(double sr,int ch,double hz,float amp=.25f,double seconds=.55){
 Buf b(ch,int(sr*seconds));for(int i=0;i<b.getNumSamples();i++)for(int c=0;c<ch;c++)b.setSample(c,i,float(amp*std::sin(6.283185307*hz*i/sr)));
 return b;
}
void process(Processor& p,Buf& b,int size=256){
 MidiBuffer m;
 for(int i=0;i<b.getNumSamples();i+=size){Buf slice(b.getArrayOfWritePointers(),b.getNumChannels(),i,jmin(size,b.getNumSamples()-i));p.processBlock(slice,m);}
}
double difference(Buf& a,Buf& b){
 double s=0;for(int i=0;i<a.getNumSamples();i++)s+=std::abs(a.getSample(0,i)-b.getSample(0,i));return s/a.getNumSamples();
}
void wave(File f,Buf& b,double rate){
 f.deleteFile();auto w=std::unique_ptr<AudioFormatWriter>(WavAudioFormat().createWriterFor(f.createOutputStream().release(),rate,b.getNumChannels(),16,{},0));
 if(w)w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());
}
int main(int argc,char** argv){
 ScopedJuceInitialiser_GUI gui; if(argc>1&&String(argv[1])=="--devices"){
  AudioDeviceManager manager;
  for(auto* t:manager.getAvailableDeviceTypes()){
   t->scanForDevices();
   printf("%s inputs [%s] outputs [%s]\n",t->getTypeName().toRawUTF8(),t->getDeviceNames(true).joinIntoString(" | ").toRawUTF8(),t->getDeviceNames(false).joinIntoString(" | ").toRawUTF8());fflush(stdout);
   if(t->getTypeName()=="Windows Audio"){auto find=[](StringArray devices){for(auto item:devices)if(item.containsIgnoreCase("Focusrite"))return item;return String();};
    auto input=find(t->getDeviceNames(true)),output=find(t->getDeviceNames(false));
    if(input.isNotEmpty()&&output.isNotEmpty()){
      std::unique_ptr<AudioIODevice> dev(t->createDevice(output,input));if(dev){
       printf("WASAPI in %s out %s\n",dev->getInputChannelNames().joinIntoString(" | ").toRawUTF8(),dev->getOutputChannelNames().joinIntoString(" | ").toRawUTF8());
       if(argc>2&&String(argv[2])=="--open"){BigInteger io;io.setBit(0);io.setBit(1);auto why=dev->open(io,io,dev->getCurrentSampleRate()>0?dev->getCurrentSampleRate():44100,dev->getDefaultBufferSize());printf("WASAPI %s %s\n",dev->isOpen()?"open":"failed",why.toRawUTF8());dev->close();}
      }
    }
   }
   if(t->getTypeName()=="ASIO")for(auto device:t->getDeviceNames(false))if(device.containsIgnoreCase("Focusrite USB")){
    std::unique_ptr<AudioIODevice> d(t->createDevice(device,device));
    if(!d)continue;
    printf("Focusrite inputs %s outputs %s\n",d->getInputChannelNames().joinIntoString(" | ").toRawUTF8(),d->getOutputChannelNames().joinIntoString(" | ").toRawUTF8());
    for(auto sr:d->getAvailableSampleRates())printf("%.0f Hz ",sr);
    for(auto n:d->getAvailableBufferSizes())printf("%d frames ",n);
    printf("\n");fflush(stdout);
    if(argc>2&&String(argv[2])=="--open"){
     BigInteger a,b;a.setBit(0);a.setBit(1);b=a;
     auto err=d->open(a,b,d->getCurrentSampleRate()>0?d->getCurrentSampleRate():44100,d->getDefaultBufferSize()>0?d->getDefaultBufferSize():256);
     printf("Open %s %.0f Hz %d samples %s\n",d->isOpen()?"OK":"FAILED",d->getCurrentSampleRate(),d->getCurrentBufferSizeSamples(),err.toRawUTF8());d->close();
    }
   }
  }
  return 0;
 }
 auto proc=std::make_unique<Processor>();auto& p=*proc;
 auto dir=File::getCurrentWorkingDirectory().getChildFile("VoxResults");dir.createDirectory();
 auto namesOld=StringArray::fromTokens("input drive output gate lowcut comp ratio delay time feedback verb room pitchStrength pitchSpeed pitchKey pitchScale pitchEnabled fxEnabled"," ","");
 for(int i=0;i<18;i++)require(p.getParameters()[i]==p.parameters.getParameter(namesOld[i])&&p.getParameters()[i]->getVersionHint()==1,"automation "+namesOld[i]);
 auto old=p.snapshot().createCopy();for(int i=old.getNumChildren();--i>=0;)if(!namesOld.contains(old.getChild(i)["id"].toString()))old.removeChild(i,nullptr);
 old.removeAllProperties(nullptr);old.getChildWithProperty("id","input").setProperty("value",3.f,nullptr);
 p.factory(17);require(p.restore(old)&&std::abs(p.val("input")-3)<.01f&&p.val("limitOn")==0&&p.order==pack(initial()),"legacy state defaults");
 for(int ch:{1,2})for(int sr:{44100,48000,96000}){
  auto layout=p.getBusesLayout();layout.inputBuses.set(0,AudioChannelSet::canonicalChannelSet(ch));layout.outputBuses.set(0,AudioChannelSet::canonicalChannelSet(ch));require(p.setBusesLayout(layout),"layout "+String(ch));
  p.factory(0);p.prepareToPlay(sr,256);
  auto dry=tone(sr,ch,183);auto x=dry;process(p,x);
  require(difference(x,dry)<1e-6&&p.getLatencySamples()==0,"dry unity "+String(sr));
  p.set("pitchEnabled",1);p.set("pitchStrength",100);p.set("pitchSpeed",5);p.set("mode",1);p.prepareToPlay(sr,256);
  Buf impulse(ch,sr/10);impulse.clear();impulse.setSample(0,0,1);process(p,impulse);int onset=-1;
  for(int i=0;i<impulse.getNumSamples();i++)if(std::abs(impulse.getSample(0,i))>.1f){onset=i;break;}
  require(onset==p.getLatencySamples()&&onset==int(std::round(.016*sr)),"pitch delay "+String(onset));
  for(float f:{70.f,113.f,224.f,431.f}){
   p.prepareToPlay(sr,256);auto t=tone(sr,ch,f);MidiBuffer m;double worst=0;
   for(int i=0;i<t.getNumSamples();i+=256){
    Buf s(t.getArrayOfWritePointers(),ch,i,jmin(256,t.getNumSamples()-i));p.processBlock(s,m);
    if(i>sr/5)worst=jmax(worst,std::abs(1200*std::log2(double(p.detected.load())/f)));
   }
   double wanted=440*std::exp2(std::round(12*std::log2(f/440.))/12);double actual=freq(t,sr);
   double err=1200*std::log2(actual/wanted);
   printf("pitch %.2f -> %.3f wanted %.3f cents %.3f worst tracker %.3f\n",f,actual,wanted,err,worst);
   require(worst<6&&std::abs(err)<8&&t.getMagnitude(0,t.getNumSamples())<1.5,"tracking + hard tune");
  }
  p.factory(0);p.set("lowcut",170);p.prepareToPlay(sr,256);auto low=tone(sr,ch,40);process(p,low);require(rms(low)<.02,"HPF attenuation");
  p.set("lowcut",20);p.set("eqOn",1);p.set("gain2",6);p.prepareToPlay(sr,256);auto mid=tone(sr,ch,2200);process(p,mid);require(std::abs(rms(mid)-.353f)<.01,"EQ +6dB");
  p.factory(0);p.set("comp",-28);p.prepareToPlay(sr,256);auto compressed=tone(sr,ch,300);process(p,compressed);require(rms(compressed)<.10&&p.reduction[0]>5,"compression");
  p.factory(0);p.set("limitOn",1);p.set("ceiling",-3);p.prepareToPlay(sr,256);auto hot=tone(sr,ch,1200,2);process(p,hot);
  require(hot.getMagnitude(0,hot.getNumSamples())<=.7081f&&p.reduction[2]>0,"limiter");
  p.factory(0);p.set("essOn",1);p.prepareToPlay(sr,256);auto ess=tone(sr,ch,9000,.7f);process(p,ess);require(p.reduction[1]>3&&rms(ess)<.46,"de-essing");
  p.factory(0);p.set("fxEnabled",0);p.set("drive",85);p.prepareToPlay(sr,256);auto bypass=dry;process(p,bypass);require(difference(dry,bypass)==0,"global bypass");
 }
 p.factory(0);p.set("drive",65);p.set("lowcut",160);p.prepareToPlay(48000,256);
 auto a=tone(48000,2,90),b=a;process(p,a);auto chain=initial();std::swap(chain[Filters],chain[ColourStage]);p.order=pack(chain);p.prepareToPlay(48000,256);process(p,b);
 require(difference(a,b)>.01,"reordering changes signal");
 MemoryBlock state;p.getStateInformation(state);p.factory(0);p.setStateInformation(state.getData(),int(state.getSize()));require(p.order==pack(chain)&&p.val("drive")==65,"session recall");
 p.set("colourOn",0);p.set("filterOn",0);p.prepareToPlay(48000,256);a=tone(48000,2,90);b=a;process(p,b);require(difference(a,b)<1e-6,"individual bypass");
 p.factory(0);p.set("pitchEnabled",1);p.set("pitchStrength",100);p.set("mode",1);p.set("custom",1);
 for(int i=0;i<12;i++)p.set(maskKey(i),i==9?1:0);
 p.prepareToPlay(48000,256);auto custom=tone(48000,2,232);process(p,custom);require(std::abs(freq(custom,48000)-220)<1,"custom scale");
 for(int form:{0,1}){
  p.set("formant",form);p.prepareToPlay(48000,256);auto vowel=tone(48000,2,0,0,1.);
  for(int i=0;i<48000;i++){
   double v=0;for(int j=1;j<42;j++){
    double f=j*128.;v+=std::sin(6.2831853*f*i/48000)*(.05/j+.05*std::exp(-std::pow((f-770)/148,2))+.025*std::exp(-std::pow((f-2050)/180,2)));
   }
   vowel.setSample(0,i,float(v));vowel.setSample(1,i,float(v));
  }
  if(!form)wave(dir.getChildFile("vowel.wav"),vowel,48000);
  process(p,vowel);wave(dir.getChildFile("form"+String(form)+".wav"),vowel,48000);
  for(int band:{770,2050}){
   double peak=0;int strongest=0;
   for(int h=band==770?5:14;h<=(band==770?9:21);h++){
    double re=0,im=0;for(int i=24000;i<48000;i++){
     double a=6.283185307*h*110*i/48000,x=vowel.getSample(0,i);
     re+=x*std::cos(a);im+=x*std::sin(a);
    }
    if(re*re+im*im>peak){peak=re*re+im*im;strongest=h*110;}
   }
   printf("Envelope %d reference %d peak %d Hz\n",form,band,strongest);
   require(std::abs(strongest-(form?band:(band==770?660:1760)))<65,"vowel envelope");
  }
  require(rms(vowel)>.001&&vowel.getMagnitude(0,48000)<1,"voiced render "+String(form));
 }
 struct ClockSource:AudioPlayHead{
  Optional<PositionInfo> getPosition() const override{PositionInfo pos;pos.setBpm(150.);return pos;}
 } clockSource;
 for(bool host:{false,true}){
  p.factory(0);p.set("sync",1);p.set("delay",100);p.set("delayOn",1);p.set("division",0);p.set("bpm",120);
  p.setPlayHead(host?&clockSource:nullptr);p.prepareToPlay(48000,256);
  Buf pulse(2,28000);pulse.clear();pulse.setSample(0,0,.5f);process(p,pulse);
  int when=host?19200:24000;
  require(pulse.getMagnitude(0,when-2)<.0001f&&pulse.getMagnitude(when-1,4)>.1f,host?"150 BPM host":"120 BPM fallback");
 }
 p.setPlayHead(nullptr);
 AudioFormatManager fm;fm.registerBasicFormats();
 std::unique_ptr<AudioFormatReader> sample;
 if(argc>1)sample.reset(fm.createReaderFor(File(argv[1])));
 if(argc>1)require(sample!=nullptr,"external reference opened");
 for(int i=0;i<int(recipes().size());i++){
  p.factory(i);int sr=sample?int(sample->sampleRate):44100;p.prepareToPlay(sr,256);
  Buf clip(2,sr*2);clip.clear();if(sample)sample->read(&clip,0,jmin(sr*2,int(sample->lengthInSamples)),0,true,true);
  else clip=tone(sr,2,187,.22f,2.);
  double start=Time::getMillisecondCounterHiRes();process(p,clip);
  float peak=clip.getMagnitude(0,clip.getNumSamples());double ms=Time::getMillisecondCounterHiRes()-start;
  printf("RENDER %02d %6.2f dB RMS %6.2f dB peak %6.2f ms\n",i,level(clip.getRMSLevel(0,0,sr)),level(peak),ms);
  require(peak>.001f&&peak<1.001f&&std::isfinite(rms(clip)),recipes()[i].name);
  wave(dir.getChildFile("take"+String(i)+".wav"),clip,sr);
 }
 p.factory(9);
 for(int sr:{44100,48000,96000})for(int size:{64,256,1024}){
  p.prepareToPlay(sr,size);auto signal=tone(sr,2,221,.3f,.5);
  double start=Time::getMillisecondCounterHiRes();process(p,signal,size);
  printf("CPU %d %d %.2f percent of realtime\n",sr,size,(Time::getMillisecondCounterHiRes()-start)/5.);
 }
 std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
 require(SuiteChecks::themes(*editor,dir,"KingKVox"),"six vocal themes");
 for(int width:{885,1180,1770}){
  editor->setSize(width,roundToInt(width*704./1180));
  auto image=editor->createComponentSnapshot(editor->getLocalBounds());
  FileOutputStream out(dir.getChildFile("rack"+String(width)+".png"));out.setPosition(0);out.truncate();require(PNGImageFormat().writeImageToStream(image,out),"UI snapshot");
 }
 printf("Failures %d\n",failures);return failures?1:0;
}

#ifndef JucePlugin_Name
#define JucePlugin_Name "KingKVox"
#endif
#include "PluginProcessor.h"
#include <cstdio>
#include "Suite.h"
#include "../../CrownPresets.h"
#include "SuiteChecks.h"
#include "../../EditorFitChecks.h"
#include "../../ReviewViews.h"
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
 ScopedJuceInitialiser_GUI gui;
 if(argc>1&&String(argv[1])=="--acceptance"){
   auto proc=std::make_unique<Processor>();proc->prepareToPlay(48000,256);
   for(int i=0;i<int(recipes().size());i++)if(recipes()[i].name=="Lucid Melody")proc->factory(i);
   std::unique_ptr<AudioProcessorEditor> ed(proc->createEditor());ed->setSize(1180,704);
   std::function<TextButton*(Component&,String)> find=[&](Component& c,String name)->TextButton*{
     if(auto* b=dynamic_cast<TextButton*>(&c))if(b->getButtonText()==name)return b;
     for(auto* child:c.getChildren())if(auto* b=find(*child,name))return b;return nullptr;
   };
   auto* toggle=find(*ed,"Simple");
   if(!toggle||!find(*ed,"Artist styles"))return 1;
   int result=0;
   ed->addToDesktop(0);ed->setVisible(true);
   auto sound=tone(48000,2,218,.25f,1.);process(*proc,sound);
   toggle->onClick();
   int step=0;
   std::function<void()> next;
   next=[&]{
     auto shot=[&](String name){if(!ReviewViews::save(*ed,name))result=4;};
     auto click=[&](String name){if(auto* b=find(*ed,name))b->onClick();else result=3;};
     switch(step++){
       case 0:{
         shot("Simple");
         std::function<Slider*(Component&,String)> dial=[&](Component& c,String id)->Slider*{
           if(auto* d=dynamic_cast<Slider*>(&c))if(d->getName()==id)return d;
           for(auto* child:c.getChildren())if(auto* d=dial(*child,id))return d;return nullptr;
         };
         for(auto id:{"pitchStrength","drive","comp","gain3","sDepth","delay","verb","output"}){
           auto* d=dial(*ed,id);if(!d){result=5;continue;}
           double old=d->getValue();d->setValue(d->proportionOfLengthToValue(.42),sendNotificationSync);
           if(std::abs(proc->val(id)-d->getValue())>.01)result=6;
           proc->set(id,float(old));
         }
         click("Artist styles");if(!ReviewViews::menu(*ed,"Styles"))result=7;PopupMenu::dismissAllActiveMenus();break;
       }
       case 1:click("Advanced");break;
       case 2:shot("Pitch");click("Waveform");break;
       case 3:shot("Waveform");click("Spectrum");break;
       case 4:shot("Spectrum");click("EQ");break;
       case 5:shot("Advanced");ed->removeFromDesktop();MessageManager::getInstance()->stopDispatchLoop();return;
     }
     Timer::callAfterDelay(120,next);
   };
   Timer::callAfterDelay(140,next);
   MessageManager::getInstance()->runDispatchLoop();return result;
 }
 if(argc>1&&String(argv[1])=="--fit"){
   auto proc=std::make_unique<Processor>();return EditorFit::run(*proc,1180,704);
 }
 if(argc>1&&String(argv[1])=="--crown"){
   {
     auto proc=std::make_unique<Processor>();
     Component parent;Suite::PresetBank bank;
     bank.attach(*proc,parent,"KingKVox",{0,0,110,28},[]{});
     TemporaryFile temp(".kkcollection");auto home=temp.getFile().getSiblingFile(Uuid().toString());
     bank.library=home;
     auto file=home.getChildFile("Group - Vocals/Take.kkstate");
     proc->set("output",-7);bank.select(3);
     require(bank.store(file)&&!bank.store(file),"native preset save and overwrite protection");
     proc->set("output",-2);bank.select(4);bank.select(5);
     require(std::abs(proc->val("output")+7)<.01,"native A recall");
     bank.select(7);require(std::abs(proc->val("output")+2)<.01,"native recall undo");
     bank.select(8);require(std::abs(proc->val("output")+7)<.01,"native recall redo");
     bank.select(6);require(std::abs(proc->val("output")+2)<.01,"native B recall");
     require(Suite::CrownShelf::pack(home,bank.identity,temp.getFile()),"native preset export");
     require(Suite::CrownShelf::unpack(temp.getFile(),"CrownNative/KingKGuitar/1",home)<0,"reject other product");
     require(Suite::CrownShelf::unpack(temp.getFile(),bank.identity,home)==1,"native preset import");
     auto files=home.findChildFiles(File::findFiles,true,"*.kkstate");
     files.removeAllInstancesOf(file);
     require(files.size()==1&&bank.loadState(files[0])&&std::abs(proc->val("output")+7)<.01,"recall imported preset");
     for(auto f:files){f.deleteFile();f.getParentDirectory().deleteFile();f.getParentDirectory().getParentDirectory().deleteFile();}
     file.deleteFile();file.getParentDirectory().deleteFile();home.deleteFile();
   }
   for(double sr:{44100.,48000.,96000.}){
     Processor p;p.set("fxEnabled",1);p.set("pitchEnabled",1);p.set("pitchStrength",100);p.prepareToPlay(sr,256);
     require(p.getLatencySamples()==roundToInt(sr*.016),"legacy pitch latency");
     p.set("livePitch",1);p.updateLatency();require(p.getLatencySamples()==roundToInt(sr*.008),"live pitch latency");
     Buf buf(2,256);MidiBuffer midi;buf.clear();buf.setSample(0,0,.1f);buf.setSample(1,0,.1f);
     int first=-1;for(int b=0;b<6;b++){p.processBlock(buf,midi);for(int i=0;i<256;i++)if(first<0&&std::abs(buf.getSample(0,i))>.000001f)first=b*256+i;buf.clear();}
     require(std::abs(first-p.getLatencySamples())<=1,"impulse arrival "+String(first));
   }
   Processor v;v.prepareToPlay(48000,256);v.set("fxEnabled",1);v.set("pitchEnabled",1);v.set("pitchStrength",100);
   Buf in(2,256);MidiBuffer events;auto sing=[&]{
     for(int n=0;n<100;n++){
       for(int j=0;j<256;j++)for(int c=0;c<2;c++)in.setSample(c,j,.16f*std::sin(float(n*256+j)*.02879793f));
       v.processBlock(in,events);
     }
   };
   v.phrase.start();sing();v.phrase.capture=false;
   require(v.phrase.count>18&&v.phrase.note(19)==57,"capture A3");
   v.phrase.shift(0,v.phrase.count,3);v.phrase.apply=true;
   auto saved=v.snapshot();v.phrase.clear();v.restore(saved);v.phrase.clock=0;sing();
   require(std::abs(v.target.load()-261.63f)<2,"edited target C4 after recall");
   auto& trace=v.phrase;
   require(trace.peaks[19].load()>0,"captured amplitude after recall");
   trace.setShape(18,23,2032,25<<4);
   require(std::abs(trace.targetNote(19,1./22.)-60.25f)<.01f,"quarter semitone vibrato");
   trace.setShape(18,23,2032,0);trace.shift(20,23,5);trace.setShape(20,23,15,3);
   require(std::abs(trace.targetNote(20,0)-60.5f)<.01f,"transition from C4 to D4");
   trace.bins[20]=59+3072;trace.bins[21]=59+3072;
   require(trace.moveEdge(20,1)&&trace.note(20)==57&&trace.note(21)==59,"non-destructive boundary shift");
   for(double sr:{44100.,48000.,96000.}){
     auto tp=std::make_unique<Processor>();auto& t=*tp;
     t.set("fxEnabled",1);t.set("pitchEnabled",1);t.set("pitchStrength",100);t.set("livePitch",1);
     t.set("output",0);t.prepareToPlay(sr,256);
     auto& a=t.phrase;a.origin=0;a.count=20;a.apply=true;
     for(int k=0;k<20;++k)a.bins[k]=57+3072;
     a.setShape(2,17,262143,(8<<11)|(5<<15));
     auto state=t.snapshot();a.clear();t.restore(state);
     require(a.formants(a.expression[7])==-2&&a.timing(a.expression[7])==12&&a.expression[18]==0,"note expression recall "+String(int(sr)));
     auto pulse=[&](int timing,bool original){
       t.prepareToPlay(sr,256);a.clock=0;a.original=original;a.setShape(2,17,15<<11,timing<<11);
       Buf b(2,int(sr*.23));b.clear();int start=int(sr*.15);
       b.setSample(0,start,.15f);b.setSample(1,start,.12f);process(t,b,193);
       int peak=0;for(int i=0;i<b.getNumSamples();++i)if(std::abs(b.getSample(1,i))>std::abs(b.getSample(1,peak)))peak=i;
       return peak-start-t.getLatencySamples();
     };
     require(pulse(8,false)==roundToInt(sr*.012)&&pulse(1,false)==-roundToInt(sr*.004)&&pulse(8,true)==0,"advance, delay and original alignment "+String(int(sr)));
     auto vowel=[&](int code){
       t.prepareToPlay(sr,256);a.clock=0;a.original=false;a.setShape(0,20,262143,code<<15);t.set("formant",1);
       auto x=tone(sr,2,220,.12f,.38);process(t,x);return x;
     };
     auto plain=vowel(0),moved=vowel(3);
     require(difference(plain,moved)>1.e-5&&std::abs(freq(moved,sr)-220)<2&&moved.getMagnitude(0,moved.getNumSamples())<1,"formant shift preserves pitch "+String(int(sr)));
   }
   v.set("rider",100);v.set("breath",15);v.set("denoise",15);v.set("learn",1);sing();v.set("learn",0);sing();
   require(std::isfinite(in.getMagnitude(0,256))&&in.getMagnitude(0,256)>0,"conditioned signal");
   auto profile=v.snapshot();Processor fresh;fresh.restore(profile);fresh.prepareToPlay(48000,256);
   auto loaded=fresh.snapshot();
   require(float(profile["roomProfile1"])>0&&float(loaded["roomProfile1"])==float(profile["roomProfile1"]),"learned floor survives state and prepare");
   for(auto sr:{44100.,48000.,96000.}){
     Processor parts;
     for(int j=1;j<Count;++j)parts.set(enable[j],0);
     parts.set("doubleOn",1);parts.set("double",0);parts.set("output",0);
     auto render=[&](int channels){
       parts.prepareToPlay(sr,256);auto source=tone(sr,channels,220,.12f,.48);process(parts,source);return source;
     };
     auto dry=render(2);
     parts.set("partOn1",1);parts.set("partInterval1",7);parts.set("partPan1",-100);parts.set("partGain1",-6);
     auto left=render(2);auto diff=difference(left,dry);
     left.addFrom(1,0,dry,1,0,dry.getNumSamples(),-1.f);
     require(diff>.001&&left.getMagnitude(1,0,left.getNumSamples())<1.e-5f,"voice one isolated left "+String(int(sr)));
     left.addFrom(0,0,dry,0,0,dry.getNumSamples(),-1.f);
     auto fifth=freq(left,sr);
     require(std::abs(fifth-220*std::exp2(7./12))<1,"isolated fifth Hz "+String(fifth,2)+" at "+String(int(sr)));
     parts.set("doubleOn",0);Buf silent(2,256);silent.clear();process(parts,silent);
     parts.set("doubleOn",1);Buf resume(2,int(sr*.1));resume.clear();process(parts,resume);
     require(resume.getMagnitude(0,resume.getNumSamples())<.00001f,"no stale harmony after bypass "+String(int(sr)));
     parts.set("partOn2",1);parts.set("partPan2",100);parts.set("partDelay2",70);
     parts.set("diatonic",1);parts.set("pitchScale",1);parts.set("partInterval1",2);
     auto both=render(2);both.addFrom(1,0,dry,1,0,dry.getNumSamples(),-1.f);
     require(both.getMagnitude(1,0,int(.069*sr))<.00001f&&both.getMagnitude(1,0,both.getNumSamples())>.001f,"second voice delay and pan "+String(int(sr)));
     auto mono=render(1);parts.set("partFormant1",3);auto altered=render(1);
     require(difference(mono,altered)>1.e-5&&std::isfinite(rms(altered))&&altered.getMagnitude(0,altered.getNumSamples())<1,"mono formant adjustment "+String(int(sr)));
   }
   return failures;
 } if(argc>1&&String(argv[1])=="--devices"){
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

#include "../Source/Desk.h"
#include <cstdio>
int main(int argc,char**argv){
 juce::ScopedJuceInitialiser_GUI init;
 using namespace kks;
 if(argc!=3||SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","").isEmpty())return 2;
 auto d=std::make_unique<Desk>(false);
 d->setSize(1366,768);
 d->install(false,{});
 auto folder=File(argv[1]);
 auto files=folder.findChildFiles(File::findFiles,true,"*.wav");
 for(auto f:files){ Lane a;a.file=f;if(!d->lib.read(a)||a.data->getMagnitude(0,a.data->getNumSamples())<=0)return 3; }
 d->addFile(files[0],false,1);
 d->lane().data.reset();d->lane().file=File();
 d->addFile(files[1],true);
 if(!d->lane().data||d->lane().file!=files[1]||d->lane().playlistRow!=1)return 4;
 Desk::RenderOptions opts(*d);
 FileOutputStream out(File::getCurrentWorkingDirectory().getChildFile("Dialog.png"));
 PNGImageFormat().writeImageToStream(opts.createComponentSnapshot(opts.getLocalBounds()),out);
 std::printf("%d decoded. Relink OK\n",files.size());
 auto mod=File(argv[2]);VST3PluginFormat fmt;OwnedArray<PluginDescription> types;
 fmt.findAllTypesForFile(types,mod.getFullPathName());
 for(auto* desc:types){
   Slot fx;fx.desc=*desc;if(!fx.load(48000))return 5;
   auto*p=fx.plugin.get();
   if(p->getNumPrograms()>1)p->setCurrentProgram(1);
   auto &params=p->getParameters();
   if(params.size()==0)return 6;
   int idx=-1;for(int ii=0;ii<params.size();ii++){auto*par=params[ii];if(par->isAutomatable()&&!par->isDiscrete()&&!par->isBoolean()&&par->getName(32)!="Bypass"){idx=ii;break;}}if(idx<0)return 10;std::printf("Testing %s initial %.4f ",params[idx]->getName(32).toRawUTF8(),params[idx]->getValue());params[idx]->setValueNotifyingHost(.43f);
   Buffer b(2,512);b.clear();MidiBuffer m;
   if(desc->isInstrument)m.addEvent(MidiMessage::noteOn(1,67,.9f),0);else b.setSample(0,16,.95f);
   p->processBlock(b,m);fx.save();
   Slot copy;copy.desc=*desc;copy.state=fx.state;
   if(!copy.load(48000))return 7;
   auto delta=std::abs(copy.plugin->getParameters()[idx]->getValue()-params[idx]->getValue());
   std::printf("%s programs %d state delta %f\n",desc->name.toRawUTF8(),p->getNumPrograms(),delta);
   if(delta>.01f)return 8;
 }
 return types.size()==2?0:9;
}



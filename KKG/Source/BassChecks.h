// Isolated audio tests, linked only into the KKBChecks runner.
#include "MetalBassCheck.h"
int runChecks(){
    using namespace juce;
    ScopedJuceInitialiser_GUI gui;
    int failed=0;
    auto check=[&](bool ok,const char* label){printf("%s %s\n",ok?"PASS":"FAIL",label);failed+=!ok;};
    auto processor=std::make_unique<Processor>();
    auto& p=*processor;
    auto metalRoot=SystemStats::getEnvironmentVariable("KKB_METAL_ROOT","");
    if(metalRoot.isNotEmpty())return checkMetalPerformance(p,File(metalRoot),File(SystemStats::getEnvironmentVariable("KKB_METAL_OUT","")));
    MidiBuffer midi;
    auto render=[&](bool impulse=false){
        p.prepareToPlay(48000,256);
        std::vector<float> result;
        AudioBuffer<float> audio(2,256);
        for(int block=0;block<32;++block){
            for(int i=0;i<256;++i){
                int n=256*block+i;
                float x=impulse?(n==0?.25f:0.f):float(.16*sin(n*.0072)+.067*sin(n*.1)+.04*sin(n*.52));
                for(int c=0;c<2;++c)audio.setSample(c,i,x);
            }
            p.processBlock(audio,midi);
            result.insert(result.end(),audio.getReadPointer(0),audio.getReadPointer(0)+256);
        }
        return result;
    };
    auto distance=[](auto& a,auto& b){
        double sum=0;for(size_t i=256;i<a.size();++i)sum+=(a[i]-b[i])*(a[i]-b[i]);return std::sqrt(sum/(a.size()-256));
    };
    auto peak=[](auto& a){return int(std::max_element(a.begin(),a.end(),[](float x,float y){return std::abs(x)<std::abs(y);})-a.begin());};
    std::vector<float> presets[8];double diff=10;
    for(int i=0;i<8;++i){
        p.bassPreset(i);auto& a=presets[i];a=render();
        for(int j=0;j<i;++j)diff=std::min(diff,distance(a,presets[j]));
        float m=std::abs(a[peak(a)]);
        printf("%s peak %.4f\n",BassRig::sounds[i].name,m);
        check(m>.04&&m<1&&std::all_of(a.begin(),a.end(),[](auto v){return std::isfinite(v);})&&
              !p.state.state["route"].toString().contains("Reverb")&&!p.state.state["route"].toString().contains("Delay"),"preset audio");
    }
    printf("minimum RMS difference %.6f\n",diff);check(diff>.002,"distinct voices");
    p.bassPreset(2);MemoryBlock saved;p.getStateInformation(saved);p.bassPreset(6);
    p.setStateInformation(saved.getData(),int(saved.getSize()));auto restored=render();
    check(distance(restored,presets[2])<1.e-5,"preset roundtrip");
    p.setParam("BassCrossover",1);auto split=render();check(distance(split,restored)>.001,"crossover");
    p.bassPreset(0);auto direct=render(true);
    printf("DI peak at %d reported %d\n",peak(direct),p.getLatencySamples());
    check(peak(direct)==p.getLatencySamples()&&std::abs(direct[peak(direct)]-.25f)<1e-5,"DI unity and latency");
    p.setParam("BassDI",0);auto bypass=render(true);
    check(bypass==direct,"cabinet bypass");
    p.setParam("CabOn",1);std::vector<float> ir[4];
    for(int i=0;i<4;++i){
        p.selectBox(i);ir[i]=render(true);
        int taps=0;for(auto v:ir[i])taps+=std::abs(v)>1.e-6;
        check(peak(ir[i])==peak(direct)&&taps>100&&(!i||ir[i]!=ir[i-1]),"aligned multi-tap factory IR");
    }
    p.setParam("BassDI",.5f);auto half=render(true);float error=0;
    for(size_t i=0;i<half.size();++i)error=std::max(error,std::abs(half[i]-.5f*(direct[i]+ir[3][i])));
    check(error<1.e-5,"parallel DI mix");
    auto wav=File::getCurrentWorkingDirectory().getNonexistentChildFile("KKB-test",".wav");
    { WavAudioFormat fmt;std::unique_ptr<AudioFormatWriter> writer(fmt.createWriterFor(wav.createOutputStream().release(),48000,1,24,{},0));
      AudioBuffer<float> a(1,1024);a.clear();a.setSample(0,300,.5f);a.setSample(0,363,.125f);
      if(!writer||!writer->writeFromAudioSampleBuffer(a,0,1024))return 2; }
    p.setParam("BassDI",0);p.loadIR(wav);auto user=render(true);int at=peak(user);
    check(p.hasCabIR()&&at==peak(direct)&&std::abs(user[at+63]/user[at]-.25f)<1e-4,"WAV timing and taps");
    saved.reset();p.getStateInformation(saved);p.bassPreset(3);p.setStateInformation(saved.getData(),int(saved.getSize()));
    check(render(true)==user,"WAV recall");wav.deleteFile();
    p.bassUnit.modern=false;p.state.state.removeProperty("bassRevision",nullptr);p.factory(3);p.route("Amp,Cab,Delay,Reverb");
    p.setParam("Delay",.2f);p.setParam("Reverb",.16f);auto legacy=render();saved.reset();p.getStateInformation(saved);
    p.bassPreset(2);p.setStateInformation(saved.getData(),int(saved.getSize()));auto again=render();
    check(!p.bassUnit.modern&&p.snapshot()[2]==12&&p.snapshot()[3]==13&&distance(legacy,again)<1.e-5,"legacy rig and ambience");
    {
        GuitarEditor editor(p);
        ComboBox *presets=nullptr,*amps=nullptr,*cabs=nullptr;
        for(auto* child:editor.getChildren())if(auto* box=dynamic_cast<ComboBox*>(child)){
            if(box->getItemText(1)=="Clean DI")presets=box;
            if(box->getItemText(0)=="Royal SV / Tube")amps=box;
            if(box->getItemText(0)=="Direct / bypass")cabs=box;
        }
        bool menus=presets&&presets->getNumItems()==9&&amps&&amps->getNumItems()==3&&cabs;
        check(menus,"editor bass menus");
        if(menus){
            presets->setSelectedId(4,sendNotificationSync);
            check(p.bassUnit.modern&&p.val("amp")==2&&p.bassUnit.cabinet==0,"editor Metalcore preset");
            cabs->setSelectedId(900003,sendNotificationSync);
            check(p.bassUnit.cabinet==2&&p.val("CabOn")==1,"editor 2x12");
            cabs->setSelectedId(1,sendNotificationSync);
            check(p.val("CabOn")==0,"editor direct");
        }
    }
    return failed;
}
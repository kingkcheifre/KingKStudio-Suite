#pragma once
namespace kks {
inline int crownFourCheck(const File& dir){
  dir.createDirectory();String log;int failures=0;
  auto check=[&](bool ok,String label){log<<String(ok?"PASS ":"FAIL ")<<label<<"\n";if(!ok)++failures;};
  auto shot=[&](Component& c,String name){auto image=c.createComponentSnapshot(c.getLocalBounds());
    FileOutputStream out(dir.getChildFile(name+".png"));out.setPosition(0);out.truncate();
    PNGImageFormat().writeImageToStream(image,out);};
  RoyalFX eq(RoyalFX::tiara);eq.prepareToPlay(48000,256);RoyalReferenceView view(eq);
  auto measure=[&](float hz){AudioBuffer<float> b(2,256);MidiBuffer midi;double input=0,output=0;int t=0;
    for(int block=0;block<160;++block){for(int i=0;i<256;++i,++t){float x=.1f*std::sin(6.28318530718*hz*t/48000.);
      b.setSample(0,i,x);b.setSample(1,i,x);if(block>=96)input+=x*x;}
      eq.processBlock(b,midi);if(block>=96)for(int i=0;i<256;++i)output+=double(b.getSample(0,i))*b.getSample(0,i);}
    return 10*std::log10(jmax(1.e-20,output/input));};
  for(int preset:{2,1,3,1}){
    view.choosePreset(preset);eq.reset();eq.eqAmount.store(0); // Simulate telemetry from the previous dynamic preset.
    float hz=preset==2?120.f:750.f;double predicted=20*std::log10(jmax(1.e-10,std::abs(eq.eqResponse(hz))));
    double measured=measure(hz);
    if(preset!=3)check(std::abs(measured-predicted)<.8&&(preset!=2||measured<-.5),"Preset "+String(preset)+" response "+String(predicted,2)+" / "+String(measured,2)+" dB");
    else check(std::isfinite(predicted)&&std::isfinite(measured),"Dynamic preset finite response");
    shot(view,"Tiara-"+String(preset));
  }
  CompView comp(Comp::factory(0),Image());comp.current.v[Comp::Mode]=1;comp.current.v[Comp::Tube]=0;comp.sync();
  auto source=Desktop::getInstance().getMainMouseSource();auto now=Time::getCurrentTime();
  auto mods=ModifierKeys(ModifierKeys::leftButtonModifier);Point<float> pos(30,40);
  auto click=[&]{MouseEvent e(source,pos,mods,1,0,0,0,0,&comp.circuit,&comp.circuit,now,pos,now,1,false);comp.circuit.mouseDown(e);};
  check(comp.circuit.selected==0,"Optical selected");shot(comp,"Compressor-Optical");
  click();check(comp.current.v[Comp::Tube]>0&&comp.circuit.selected==1,"Click selects Tube");shot(comp,"Compressor-Tube");
  click();check(comp.current.v[Comp::Tube]==0&&int(comp.current.v[Comp::Mode])==2&&comp.circuit.selected==2,"Click selects FET");shot(comp,"Compressor-FET");
  click();check(int(comp.current.v[Comp::Mode])==1&&comp.circuit.selected==0,"Click cycles to Optical");
  dir.getChildFile("Results.txt").replaceWithText(log);return failures;
}
}

#pragma once
namespace kks {
inline int tiaraThreeCheck(const File& dir){
  dir.createDirectory();String log;int failures=0;
  auto check=[&](bool ok,String label){log<<String(ok?"PASS ":"FAIL ")<<label<<"\n";if(!ok)++failures;};
  auto shot=[&](Component& c,String name){FileOutputStream out(dir.getChildFile(name+".png"));out.setPosition(0);out.truncate();
    PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds()),out);};
  RoyalFX fx(RoyalFX::tiara);fx.prepareToPlay(48000,256);RoyalReferenceView view(fx);
  view.choosePreset(2);double shelf=20*std::log10(std::abs(fx.eqResponse(120,true)));
  check(shelf<-.5,"Low shelf configured response "+String(shelf,2)+" dB");
  view.choosePreset(3);fx.reset();AudioBuffer<float> b(2,256);MidiBuffer midi;
  for(int n=0;n<80;++n){b.clear();fx.processBlock(b,midi);}
  double nominal=20*std::log10(std::abs(fx.eqResponse(2800,true)));
  double live=20*std::log10(std::abs(fx.eqResponse(2800)));
  check(std::abs(nominal)>.5&&std::abs(live)<.1,"Dynamic configured / silent live "+String(nominal,2)+" / "+String(live,2)+" dB");
  shot(view,"Dynamic-silent");
  for(int n=0;n<80;++n){for(int i=0;i<256;++i){float x=std::sin(6.28318530718*2800*(n*256+i)/48000.);
    b.setSample(0,i,.2f*x);b.setSample(1,i,.02f*x);}fx.processBlock(b,midi);}
  double active=20*std::log10(std::abs(fx.eqResponse(2800)));
  check(std::abs(active-live)>.2,"Live dynamic response changes "+String(active,2)+" dB");
  view.choosePreset(1);fx.reset();
  for(int n=0;n<80;++n){for(int i=0;i<256;++i){float x=std::sin(6.28318530718*1000*(n*256+i)/48000.);
    b.setSample(0,i,.2f*x);b.setSample(1,i,.02f*x);}fx.processBlock(b,midi);}
  float l=fx.outputChannelDb[0].load(),r=fx.outputChannelDb[1].load();
  check(std::abs(l-r-20)<.3,"Independent output channels "+String(l-r,2)+" dB");
  for(int n=0;n<80;++n){b.clear();fx.processBlock(b,midi);}
  check(fx.outputChannelDb[0].load()<=-99&&fx.outputChannelDb[1].load()<=-99,"Output silence");
  for(float v:{0.f,.5f,1.f}){for(int id:{0,1,2,6,7,8,100,101,102,105,106,107,110,111,112,118})
    if(view.sliders[id])view.sliders[id]->setValue(view.sliders[id]->proportionOfLengthToValue(v),sendNotificationSync);
    shot(view,"Knobs-"+String(v,1));}
  dir.getChildFile("Results.txt").replaceWithText(log);return failures;
}
}

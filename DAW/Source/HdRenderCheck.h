#pragma once
namespace kks {
inline int hdRenderCheck(const File& dir){
  dir.createDirectory();
  RoyalFX fx(RoyalFX::tiara);fx.prepareToPlay(48000,256);
  RoyalReferenceView view(fx);view.setVisible(true);view.choosePreset(2);
  String report="CPU offscreen rendering, milliseconds per frame\n";
  for(int scale:{1,2}){
    Image image(Image::ARGB,view.getWidth()*scale,view.getHeight()*scale,true);
    std::vector<double> times;
    for(int n=0;n<100;++n){
      auto start=Time::getMillisecondCounterHiRes();
      if(view.sliders[0])view.sliders[0]->setValue(view.sliders[0]->proportionOfLengthToValue(float(n%20)/19),sendNotificationSync);
      Graphics g(image);g.addTransform(AffineTransform::scale(float(scale)));
      view.paintEntireComponent(g,true);
      double ms=Time::getMillisecondCounterHiRes()-start;
      if(n>=10)times.push_back(ms);
    }
    std::sort(times.begin(),times.end());double sum=0;for(auto t:times)sum+=t;
    report<<String(scale)<<"x mean "<<String(sum/times.size(),3)<<" p50 "<<String(times[times.size()/2],3)<<" p95 "<<String(times[times.size()*95/100],3)<<"\n";
  }
  dir.getChildFile("Rendering.txt").replaceWithText(report);return 0;
}
}

#pragma once
namespace ReviewViews {
using namespace juce;
inline bool save(Component& c,String name){
  auto image=c.createComponentSnapshot(c.getLocalBounds(),true,1.25f);
  auto file=File::getCurrentWorkingDirectory().getChildFile(name+".png");
  TemporaryFile out(file);
  {FileOutputStream f(out.getFile());if(!PNGImageFormat().writeImageToStream(image,f))return false;}
  return out.overwriteTargetFileWithTemporary();
}
inline bool menu(Component& editor,String name){
  if(auto* m=Component::getCurrentlyModalComponent())if(m!=&editor&&m->getWidth()>40)return save(*m,name);
  auto& d=Desktop::getInstance();
  for(int i=d.getNumComponents();--i>=0;){
    auto* c=d.getComponent(i);if(!c||c==&editor||!c->isShowing()||c->getWidth()<100||c->getHeight()<70)continue;
    if(c->getWindowHandle()==editor.getWindowHandle()||c->getWidth()>1000)continue;
    if(save(*c,name))return true;
  }
  return false;
}
}

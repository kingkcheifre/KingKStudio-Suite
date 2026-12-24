#pragma once
namespace SuiteChecks {
using namespace juce;
inline ComboBox* picker(Component& c){
 if(auto* box=dynamic_cast<ComboBox*>(&c);box&&box->getItemText(0)=="Follow DAW Theme")return box;
 for(auto* child:c.getChildren())if(auto* b=picker(*child))return b;
 return nullptr;
}
inline bool themes(Component& editor,File dir,String name){
 if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")!="1")return true;
 auto* box=picker(editor);if(!box||box->getNumItems()!=KksTheme::count+3)return false;
 int original=box->getSelectedId();
 auto width=editor.getWidth(),height=editor.getHeight();
 for(int i=0;i<6;i++){
  editor.setSize(name=="KingKGuitar"?(i%2?1200:960):name=="KingKDrums"?(i%2?1160:872):(i%2?1180:885),
                 name=="KingKGuitar"?(i%2?760:600):name=="KingKDrums"?(i%2?684:514):(i%2?704:528));
  box->setSelectedId(10+i,dontSendNotification);box->onChange();
  if(Suite::read(name,-1)!=i)return false;
  auto image=editor.createComponentSnapshot(editor.getLocalBounds());
  FileOutputStream out(dir.getChildFile(name+String(i)+".png"));out.setPosition(0);out.truncate();
  if(!PNGImageFormat().writeImageToStream(image,out))return false;
 }
 editor.setSize(width,height);box->setSelectedId(original,dontSendNotification);box->onChange();
 return true;
}
}

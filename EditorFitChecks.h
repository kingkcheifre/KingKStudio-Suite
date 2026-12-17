#pragma once
namespace EditorFit {
using namespace juce;
inline Suite::PresetBank* locate(Component& c){
 if(auto* b=dynamic_cast<Suite::PresetBank*>(&c))return b;
 for(auto* child:c.getChildren())if(auto* b=locate(*child))return b;
 return nullptr;
}
inline int run(AudioProcessor& p,int width,int height){
 if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")!="1")return 44;
 p.prepareToPlay(48000,256);
 std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
 if(!editor)return 45;
 editor->setVisible(true);
 auto* bank=locate(*editor);if(!bank)return 46;
 auto target=bank->library.getNonexistentChildFile("Fit QA",".kkstate",true);
 if(!bank->store(target)||!bank->loadState(target))return 47;
 target.deleteFile();
 bank->select(3);bank->select(4);bank->select(5);bank->select(7);bank->select(8);
 if(bank->back.isEmpty()||!bank->forward.isEmpty())return 48;
 int completed=0;
 for(int theme=0;theme<6;theme++){
   auto* box=SuiteChecks::picker(*editor);if(!box||box->getNumItems()!=6)return 49;
   box->setSelectedItemIndex(theme,dontSendNotification);box->onChange();
   for(auto area:{Point<int>(1366,768),Point<int>(1920,1080),Point<int>(2560,1440),Point<int>(3440,1440)}){
     for(double dpi:{1.,1.25,1.5}){
       double scale=jlimit(.24,.87,jmin(area.x*.76/(dpi*width),(area.y/dpi-50)*.76/height));
       editor->setSize(roundToInt(scale*width),roundToInt(scale*height));
       auto bounds=editor->getLocalArea(bank,bank->getLocalBounds());
       if(!editor->getLocalBounds().contains(bounds)||bounds.getWidth()<15||bounds.getHeight()<6)return 50;
       for(auto point:{bounds.getCentre(),bounds.reduced(2).getTopLeft(),bounds.reduced(2).getBottomRight()})
         if(editor->getComponentAt(point)!=bank){
           auto* hit=editor->getComponentAt(point);
           printf("bounds %s point %s visible %d hit %s\n",bounds.toString().toRawUTF8(),point.toString().toRawUTF8(),int(bank->isVisible()),hit?typeid(*hit).name():"none");return 51;
         }
       auto image=editor->createComponentSnapshot(editor->getLocalBounds(),true,float(dpi));
       if(!image.isValid()||image.getPixelAt(roundToInt(dpi*bounds.getCentreX()),roundToInt(dpi*bounds.getCentreY())).isTransparent())return 52;
       ++completed;
     }
   }
 }
 printf("PASS %s %d simulated editor fit, preset hit tests and rendering checks\n",p.getName().toRawUTF8(),completed);
 return 0;
}
}

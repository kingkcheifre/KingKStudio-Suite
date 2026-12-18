#pragma once
// Shared by the plugin editors. JUCE VST3 host wrappers carry different state,
// so raw processor presets use distinct identities and separate storage.
namespace Suite {
using namespace juce;
#include "DAW/Source/CrownShelf.h"

struct PresetBank final : TextButton {
  AudioProcessor* processor=nullptr;
  String identity;
  File library;
  MemoryBlock compare[2],back,forward;
  std::unique_ptr<FileChooser> chooser;
  std::function<void()> refresh;
  PresetBank():TextButton("Presets"){
    setTooltip("Search user presets, save a snapshot, compare A/B or exchange trusted collections");
    onClick=[this]{menu();};
  }
  void attach(AudioProcessor& p,Component& parent,String product,Rectangle<int> area,std::function<void()> update){
    processor=&p;identity="CrownNative/"+product+"/1";
    library=pref(product).getSiblingFile("Crown presets");
    refresh=std::move(update);parent.addAndMakeVisible(*this);setBounds(area);
  }
  MemoryBlock read(){
    MemoryBlock state;processor->getStateInformation(state);return state;
  }
  bool recall(const MemoryBlock& data,int direction=0){
    if(data.isEmpty()||data.getSize()>10*1024*1024)return false;
    auto xml=AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize()));
    if(!xml)return false;
    auto old=read();
    auto current=AudioProcessor::getXmlFromBinary(old.getData(),int(old.getSize()));
    if(!current||current->getTagName()!=xml->getTagName())return false;
    processor->setStateInformation(data.getData(),int(data.getSize()));
    if(direction<0){forward=std::move(old);back.reset();}
    else {back=std::move(old);forward.reset();}
    if(refresh)refresh();
    return true;
  }
  bool store(File target){
    auto data=read();
    if(!target.isAChildOf(library)||target.exists()||data.isEmpty()||data.getSize()>10*1024*1024)return false;
    XmlElement xml("CrownPreset");
    xml.setAttribute("plugin",identity);xml.setAttribute("data",data.toBase64Encoding());
    return target.getParentDirectory().createDirectory().wasOk()&&xml.writeTo(target);
  }
  bool loadState(File file){
    if(!file.existsAsFile()||file.getSize()>16*1024*1024)return false;
    auto xml=parseXML(file);MemoryBlock block;
    return xml&&xml->hasTagName("CrownPreset")&&xml->getStringAttribute("plugin")==identity
      &&block.fromBase64Encoding(xml->getStringAttribute("data"))&&recall(block);
  }
  void notify(String msg){
    AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Crown presets",msg);
  }
  void menu(){
    PopupMenu m;
    m.addSectionHeader("User presets  /  "+processor->getName());
    m.addItem(1,"Search, favorites and recent...");m.addItem(2,"Save new preset...");
    m.addSeparator();
    for(int i=0;i<2;++i){
      String slot=i?"B":"A";
      m.addItem(3+i,"Store "+slot);m.addItem(5+i,"Recall "+slot,!compare[i].isEmpty());
    }
    m.addItem(7,"Undo preset recall",!back.isEmpty());m.addItem(8,"Redo preset recall",!forward.isEmpty());
    m.addSeparator();m.addItem(9,"Export user collection...");m.addItem(10,"Import trusted collection...");
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[s=SafePointer<PresetBank>(this)](int id){
      if(s&&id)s->select(id);
    });
  }
  void select(int id){
    if(id==3||id==4){compare[id-3]=read();return;}
    if(id>=5&&id<=8){
      if(!recall(id==7?back:id==8?forward:compare[id-5],id==7?-1:1))notify("Could not restore this snapshot.");
      return;
    }
    if(!library.createDirectory().wasOk()){notify("Cannot access the user preset folder.");return;}
    auto safe=SafePointer<PresetBank>(this);
    if(id==1){
      auto shelf=std::make_unique<CrownShelf>(library,identity,[safe](File f){
        if(safe&&!safe->loadState(f))safe->notify("Missing or invalid native preset.");
      });
      CallOutBox::launchAsynchronously(std::move(shelf),getScreenBounds(),nullptr);return;
    }
    if(id==2){
      auto* w=new AlertWindow("Save user preset","Settings and media references only. Keep linked files available.",MessageBoxIconType::NoIcon);
      w->addTextEditor("name","","Name");w->addTextEditor("group","","Category (optional)");
      w->addButton("Save",1);w->addButton("Cancel",0);
      w->enterModalState(true,ModalCallbackFunction::create([safe,w](int ok){
        if(!ok||!safe)return;
        auto name=File::createLegalFileName(w->getTextEditorContents("name").trim()).substring(0,80);
        auto group=File::createLegalFileName(w->getTextEditorContents("group").trim()).substring(0,64);
        auto dir=group.isEmpty()?safe->library:safe->library.getChildFile("Group - "+group);
        if(name.isEmpty()||!safe->store(dir.getNonexistentChildFile("Preset - "+name,".kkstate",true)))
          safe->notify("Enter a valid preset name and check folder access.");
      }),true);return;
    }
    bool exporting=id==9;
    chooser=std::make_unique<FileChooser>(exporting?"Export settings (may contain local file paths)":"Open trusted settings only",library,"*.kkcollection");
    chooser->launchAsync((exporting?FileBrowserComponent::saveMode:FileBrowserComponent::openMode)|FileBrowserComponent::canSelectFiles,[safe,exporting](const FileChooser& dialog){
      auto file=dialog.getResult();if(!safe||file==File())return;
      if(exporting){
        auto to=file.withFileExtension("kkcollection");
        if(to.exists()){safe->notify("Choose a new file name to protect the existing collection.");return;}
        safe->notify(CrownShelf::pack(safe->library,safe->identity,to)?"Collection saved. Check for personal paths before sharing.":"No matching presets or export failed.");
      }else{
        int n=CrownShelf::unpack(file,safe->identity,safe->library);
        safe->notify(n>0?String(n)+" presets imported. Linked media must remain available.":"Invalid collection, wrong product or write failure.");
      }
    });
  }
};
}

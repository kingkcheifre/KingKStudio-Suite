#pragma once
// The DAW and the independent VST3 share parameter editing, preset schema and metering.
struct CrownStore {
  static File folder(String product){
    return Suite::pref("Crown Suite").getSiblingFile("Crown presets").getChildFile(product);
  }
  static bool save(String product,String name,XmlElement& x){
    auto dir=folder(product);name=File::createLegalFileName(name.trim()).substring(0,80);
    if(name.isEmpty()||dir.createDirectory().failed())return false;
    x.setAttribute("product",product);
    auto f=dir.getNonexistentChildFile(name,".kcp",false);
    return x.writeTo(f);
  }
  static Array<File> files(String product){
    auto a=folder(product).findChildFiles(File::findFiles,false,"*.kcp");a.sort();return a;
  }
  static void ask(Component* owner,std::function<void(String)> fn){
    auto w=new AlertWindow("Save Crown preset","Enter a unique name",MessageBoxIconType::NoIcon,owner);
    w->addTextEditor("name","");w->addButton("Save",1,KeyPress(KeyPress::returnKey));w->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
    w->enterModalState(true,ModalCallbackFunction::create([w,fn](int n){if(n)fn(w->getTextEditorContents("name"));}),true);
  }
};

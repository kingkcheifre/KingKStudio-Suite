// Desk mixer actions. Never replace a channel's identity or its routing.
void presetItems(PopupMenu& menu){
  PopupMenu presets;
  presets.addItem(8101,"Save rack preset...");
  presets.addItem(8102,"Load rack preset...");
  presets.addItem(8103,"Manage rack presets...");
  menu.addSubMenu("Rack presets",presets);
}
bool saveRackPreset(File file,bool master){
  XmlElement doc("KKS_RACK");
  doc.setAttribute("format",1);doc.setAttribute("master",master);
  auto rack=master?song.masterSpace:lane().rack;
  rack->serialize(doc);
  (master?song.eq:lane().eq).save(doc);
  (master?song.comp:lane().comp).save(doc);
  (master?song.crown:lane().crown).save(doc);
  if(master){
    int i=0;for(auto* item:doc.getChildWithTagNameIterator("Insert"))item->setAttribute("row",song.masterRow(i++));
    doc.setAttribute("limiterRow",song.guardRow());doc.setAttribute("limiter",song.guard.enabled);
    doc.setAttribute("input",song.guard.input);doc.setAttribute("threshold",song.guard.threshold);
    doc.setAttribute("imperialMaster",song.guard.imperialState);doc.setAttribute("ceiling",song.guard.ceiling);doc.setAttribute("attack",song.guard.attack);doc.setAttribute("release",song.guard.release);
    doc.setAttribute("width",song.width);doc.setAttribute("glue",song.glue);
    // Project-specific mix moves are never portable rack settings.
    auto layout=song.suite;layout.moves.clear();layout.level[0]=layout.level[1]=0;layout.save(doc);
  }else doc.setAttribute("compression",lane().compression);
  return doc.writeTo(file);
}
bool loadRackPreset(File file,bool master){
  auto x=parseXML(file);
  if(!x||!x->hasTagName("KKS_RACK")||x->getIntAttribute("format")!=1||!x->getChildByName("ChannelEQ")){
    message="Invalid mixer rack preset";return false;
  }
  if(master!=x->getBoolAttribute("master")){
    message=master?"Choose a master rack preset":"Choose a channel rack preset";return false;
  }
  auto old=master?song.masterSpace:lane().rack;
  Lane fresh;auto rack=fresh.rack;rack->restore(*x);rack->id=old->id;
  rack->split=old->split;
  if(!master)fresh.keySource=lane().keySource;
  auto& slots=rack->slots;
  int count=0;
  for(auto* item:x->getChildWithTagNameIterator("Insert"))++count;
  if(count!=int(slots.size())||count>9){message="Incompatible insert list";return false;}
  auto instrument=[](auto& v){return !v.empty()&&v.front()->desc.isInstrument;};
  if(master&&instrument(slots)){message="Cannot load an instrument on master";return false;}
  bool retain=!master&&instrument(old->slots)&&!instrument(slots);
  if(rack->split&&!retain&&(!instrument(slots)||slots.front()->desc.name!="KingKDrums")){
    message="Preset does not match the split drum routing";return false;
  }
  if(retain&&count>=9){message="Not enough slots beside the instrument";return false;}
  // Reuse the project loader's trust, quarantine and state restoration rules.
  activate(fresh);
  for(auto& f:slots)if(!f->plugin){
    message="Rack unchanged. Restore or scan "+f->desc.name;
    if(!suiteProbe)AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Rack presets",message);
    return false;
  }
  if(retain)slots.insert(slots.begin(),old->slots.front());
  rack->rate=engine.sr;
  ChannelEQ eq;eq.read(*x);
  closeEditors();remember();
  if(master){
    song.masterSpace=rack;song.masterRows.clear();
    int i=0;for(auto* item:x->getChildWithTagNameIterator("Insert")){
      auto token=slots[i]->token;song.masterRows[token]=jlimit(0,9,item->getIntAttribute("row",i));++i;
    }
    song.limiterRow=jlimit(-1,9,x->getIntAttribute("limiterRow",-1));
    auto val=[&](const char* key,float lo,float hi,float def){return jlimit(lo,hi,float(x->getDoubleAttribute(key,def)));};
    song.guard={x->getBoolAttribute("limiter"),val("input",-18,18,0),val("threshold",-24,0,-1),val("ceiling",-12,0,-1),val("attack",.1f,4,.6f),val("release",10,1000,110)};
    song.guard.imperialState=x->getStringAttribute("imperialMaster");
    song.width=val("width",0,2,1);song.glue=val("glue",0,1,0);
    MixRecall layout;layout.read(*x);
    song.suite.engineerRow=layout.engineerRow;song.suite.studioRow=layout.studioRow;
    song.suite.studioOn=layout.studioOn;
    if(song.suite.moves.empty())song.suite.engineerOn=layout.engineerOn;
    song.eq=eq;song.comp.read(*x);song.crown.read(*x);
  }else{
    auto& l=lane();l.rack=rack;l.eq=eq;l.comp.read(*x);l.crown.read(*x);
    l.compression=jlimit(0.f,1.f,float(x->getDoubleAttribute("compression")));
  }
  changed();refreshPage();message="Loaded "+file.getFileNameWithoutExtension();return true;
}
void rackPreset(int cmd,bool master){
  auto dir=sub("Mixer Rack Presets");
  if(cmd==8103){dir.startAsProcess();return;}
  bool saveMode=cmd==8101;
  auto target=master?song.masterSpace:lane().rack;
  chooser=std::make_unique<FileChooser>(saveMode?"Save rack preset":"Load rack preset",dir,"*.kksrack");
  chooser->launchAsync(FileBrowserComponent::canSelectFiles|(saveMode?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode),
    [w=SafePointer<Desk>(this),master,saveMode,target](const FileChooser& c){
      auto f=c.getResult();
      if(!w||f==File()||w->job||w->recording()||(!master&&!w->projectLoaded())||
          target!=(master?w->song.masterSpace:w->lane().rack))return;
      if(!saveMode){w->loadRackPreset(f,master);return;}
      if(!f.hasFileExtension("kksrack")){
        f=f.withFileExtension(".kksrack");if(f.exists()){w->message="File exists. Select it to confirm overwrite.";return;}
      }
      w->message=w->saveRackPreset(f,master)?"Rack preset saved":"Could not save rack preset";
    });
}
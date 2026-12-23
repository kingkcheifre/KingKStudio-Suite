// Native controls are identified by the installed suite location and hosted
// parameter IDs. Third-party processors never enter this path.
struct NativeControl {
  String rack,slot,parameter;
  float value[2]{};
  static bool owned(const Slot& f){
    if(f.desc.pluginFormatName!="VST3"||f.desc.fileOrIdentifier.isEmpty())return false;
    auto root=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory()
      .getParentDirectory().getChildFile("VST3");
    File path(f.desc.fileOrIdentifier);
    return path.isAChildOf(root)&&
      (f.desc.manufacturerName=="KingK Audio"||f.desc.manufacturerName=="KingKStudio"||
       f.desc.manufacturerName=="KingKVox");
  }
  static AudioProcessorParameter* findParameter(Slot& f,const String& id){
    if(!f.plugin||!owned(f))return nullptr;
    for(int i=0;i<f.plugin->getParameters().size();++i)
      if(auto* p=f.plugin->getHostedParameter(i))
        if(p->getParameterID()==id&&p->isAutomatable()&&!p->isMetaParameter())return p;
    return nullptr;
  }
  static Insert copy(const Insert& source,double sr,bool multi,bool keyed){
    if(!source||!source->plugin||!owned(*source))return {};
    auto f=std::make_shared<Slot>();
    f->desc=source->desc;f->token=source->token;f->bypass=source->bypass;
    f->trimDb=source->trimDb.load();f->rigTriggers=source->rigTriggers;f->midiBindings=source->midiBindings;
    f->windowState=source->windowState;
    source->save();f->state=source->state;f->controller=source->controller;
    return f->load(sr,multi,keyed)?f:Insert{};
  }
  void save(XmlElement& x)const{
    auto* e=x.createNewChildElement("NativeMove");e->setAttribute("rack",rack);
    e->setAttribute("slot",slot);e->setAttribute("parameter",parameter);
    e->setAttribute("a",value[0]);e->setAttribute("b",value[1]);
  }
};
// Only values owned by the mixer are captured. Rack IDs survive reordering.
struct MixPoint {
  float gain=0,pan=0,compression=0;
  ChannelEQ eq;Comp comp;CrownBands crown;
  void save(XmlElement& x)const{
    x.setAttribute("g",gain);x.setAttribute("p",pan);x.setAttribute("c",compression);
    eq.save(x);comp.save(x);crown.save(x);
  }
  void read(XmlElement& x){
    gain=float(jlimit(-60.,12.,x.getDoubleAttribute("g")));pan=float(jlimit(-1.,1.,x.getDoubleAttribute("p")));
    compression=float(jlimit(0.,1.,x.getDoubleAttribute("c")));eq.read(x);comp.read(x);crown.read(x);
  }
  static void exchange(auto& current,auto& from,auto& to){
    if(from==to)return;
    if(current==from)current=to;
    else from=to=current; // A later manual edit owns this parameter on both sides.
  }
  void switchTo(Lane& l,MixPoint& next){
    auto one=[&](auto& a,auto& b,auto& c){exchange(a,b,c);};
    one(l.gain,gain,next.gain);one(l.pan,pan,next.pan);one(l.compression,compression,next.compression);
    one(l.eq.bypass,eq.bypass,next.eq.bypass);
    one(l.crown.flip,crown.flip,next.crown.flip);one(l.crown.room,crown.room,next.crown.room);
    for(int j=0;j<4;j++)one(l.crown.off[j],crown.off[j],next.crown.off[j]);
    for(int j=0;j<Comp::Count;j++)one(l.comp.v[j],comp.v[j],next.comp.v[j]);
    for(int j=0;j<3;j++){
      auto& a=l.eq.bands[j];auto& b=eq.bands[j];auto& c=next.eq.bands[j];
      one(a.db,b.db,c.db);one(a.hz,b.hz,c.hz);one(a.q,b.q,c.q);one(a.bypass,b.bypass,c.bypass);
      one(l.crown.squeeze[j],crown.squeeze[j],next.crown.squeeze[j]);
      one(l.crown.heat[j],crown.heat[j],next.crown.heat[j]);
      one(l.crown.duck[j],crown.duck[j],next.crown.duck[j]);
      one(l.crown.image[j],crown.image[j],next.crown.image[j]);
    }
  }
};
struct MixRecall {
  int engineerRow=-1,studioRow=-1;
  bool engineerOn=false,studioOn=false;
  bool engineerApproved=false;
  bool centralMaster=false;
  std::set<String> protectedRacks;
  std::vector<NativeControl> nativeMoves;
  float level[2]{};
  std::map<String,std::array<MixPoint,2>> moves;
  void save(XmlElement& doc)const{
    auto& x=*doc.createNewChildElement("MixRecall");
    x.setAttribute("engineer",engineerRow);x.setAttribute("master",studioRow);
    x.setAttribute("mixOn",engineerOn);x.setAttribute("masterOn",studioOn);
    x.setAttribute("engineerApproved",engineerApproved);
    x.setAttribute("centralMaster",centralMaster);
    for(auto& id:protectedRacks)x.createNewChildElement("ProtectedRack")->setAttribute("id",id);
    for(auto& move:nativeMoves)move.save(x);
    x.setAttribute("before",level[0]);x.setAttribute("after",level[1]);
    for(auto& [id,points]:moves){
      auto& row=*x.createNewChildElement("Move");row.setAttribute("rack",id);
      points[0].save(*row.createNewChildElement("A"));points[1].save(*row.createNewChildElement("B"));
    }
  }
  void read(XmlElement& doc){
    *this={};auto* x=doc.getChildByName("MixRecall");
    if(!x){
      // Projects predating MixRecall used the central mastering path by default.
      engineerRow=studioRow=-1;centralMaster=false;
      engineerOn=studioOn=true;return;
    }
    engineerRow=jlimit(-1,10,x->getIntAttribute("engineer"));studioRow=jlimit(-1,10,x->getIntAttribute("master"));
    engineerOn=x->getBoolAttribute("mixOn",true);studioOn=x->getBoolAttribute("masterOn",true);
    engineerApproved=x->getBoolAttribute("engineerApproved",false);
    centralMaster=x->getBoolAttribute("centralMaster",false);
    for(auto* p:x->getChildWithTagNameIterator("ProtectedRack"))protectedRacks.insert(p->getStringAttribute("id"));
    for(auto* p:x->getChildWithTagNameIterator("NativeMove")){
      NativeControl m;m.rack=p->getStringAttribute("rack");m.slot=p->getStringAttribute("slot");
      m.parameter=p->getStringAttribute("parameter");
      m.value[0]=float(jlimit(0.,1.,p->getDoubleAttribute("a")));
      m.value[1]=float(jlimit(0.,1.,p->getDoubleAttribute("b")));
      if(m.rack.isNotEmpty()&&m.slot.isNotEmpty()&&m.parameter.isNotEmpty())nativeMoves.push_back(m);
    }
    level[0]=float(jlimit(-60.,6.,x->getDoubleAttribute("before")));level[1]=float(jlimit(-60.,6.,x->getDoubleAttribute("after")));
    for(auto* row:x->getChildWithTagNameIterator("Move")){
      auto* a=row->getChildByName("A");auto* b=row->getChildByName("B");if(!a||!b)continue;
      auto& pair=moves[row->getStringAttribute("rack")];pair[0].read(*a);pair[1].read(*b);
    }
  }
};

#pragma once
struct DependencyReport {
  struct Item { bool critical; String owner,detail; File file; };
  std::vector<Item> items;
  void add(bool critical,String owner,String detail,File file={}){
    items.push_back({critical,owner,detail,file});
  }
  bool failed()const{for(auto& i:items)if(i.critical)return true;return false;}
  String text()const{
    if(items.empty())return "No missing dependencies detected. Third-party internal resources may require manual verification.";
    String s;
    for(auto& i:items)s+=(i.critical?"ERROR  ":"WARNING  ")+i.owner+"  /  "+i.detail+"\n";
    return s;
  }
  static DependencyReport inspect(const Song& song,std::function<bool(const PluginDescription&)> blocked={}){
    DependencyReport r;
    auto media=[&](String owner,String path){
      if(path.isEmpty())return;
      if(!File::isAbsolutePath(path)){r.add(true,owner,"Unresolved media path: "+path);return;}
      File f(path);if(!f.existsAsFile())r.add(true,owner,"Missing media: "+path,f);
    };
    auto rack=[&](const std::shared_ptr<Rack>& rack,String owner){
      for(auto& f:rack->slots){
        String label=owner+" / "+f->desc.name;
        if(blocked&&blocked(f->desc))r.add(!f->bypass,label,"Disabled or quarantined plugin");
        else if(!f->plugin)r.add(!f->bypass,label,"Plugin unavailable or failed to initialize: "+f->error);
        if(f->desc.pluginFormatName=="VST3"||f->desc.pluginFormatName=="VST"){
          File p(f->desc.fileOrIdentifier);
          if(File::isAbsolutePath(f->desc.fileOrIdentifier)&&!p.exists())
            r.add(!f->bypass,label,"Plugin location missing: "+p.getFullPathName(),p);
          if(f->plugin&&!f->bypass&&!NativeControl::owned(*f))
            r.add(false,label,"Offline support and internal resources cannot be verified automatically");
        }
      }
    };
    std::map<String,int> ids;
    for(int i=0;i<int(song.lanes.size());++i)ids[song.lanes[i].rack->id]=i;
    for(auto& l:song.lanes){
      String name=l.name.isEmpty()?l.rack->id:l.name;
      if(l.file!=File()){
        media(name,l.file.getFullPathName());
        if(l.file.existsAsFile()&&!l.data)r.add(true,name,"Audio could not be decoded: "+l.file.getFullPathName(),l.file);
      }
      if(l.printPath!=File()&&!l.printPath.existsAsFile())r.add(true,name,"Frozen audio missing: "+l.printPath.getFullPathName(),l.printPath);
      media(name,l.sound.sfPath);media(name,l.sound.mapPath);
      if(l.sound.custom&&l.sound.custom->missing)r.add(true,name,"Incomplete custom sample map");
      if(l.sound.sfPath.isNotEmpty()&&!l.sound.external)r.add(true,name,"SoundFont could not be loaded");
      for(auto& route:{l.bus,l.send,l.keySource,l.parent})
        if(route.isNotEmpty()&&!ids.count(route))r.add(true,name,"Disconnected mixer route: "+route);
      rack(l.rack,name);
    }
    rack(song.masterSpace,"Master");
    for(auto p:song.patterns)for(auto c:p.getChildWithName("Channels"))
      for(auto key:{"path","layer"})media(p["name"].toString()+" / "+c["name"].toString(),c[key].toString());
    std::vector<int> state(song.lanes.size());
    std::function<void(int)> visit=[&](int i){
      if(state[i]==2)return;
      if(state[i]==1){r.add(true,song.lanes[i].name,"Feedback cycle in mixer routing");return;}
      state[i]=1;
      for(auto route:{song.lanes[i].bus,song.lanes[i].send})
        if(auto it=ids.find(route);it!=ids.end())visit(it->second);
      state[i]=2;
    };
    for(int i=0;i<int(state.size());++i)visit(i);
    return r;
  }
};

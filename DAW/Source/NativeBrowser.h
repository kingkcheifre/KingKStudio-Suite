// Members of Desk. Stable program IDs and bundled class IDs, never a name-prefix scan.
enum class NativeKind { strings, module, engineer, master, delay, reverb, royal };
struct NativePlugin {
  const char *name,*type,*image;
  NativeKind kind;
  int program;
  uint32 uid;
  bool instrument;
  const char *maker;
  int category()const{return kind==NativeKind::strings?0:kind==NativeKind::module&&uid!=0xb3ca5cc8?1:2;}
  bool suite()const{return kind==NativeKind::engineer||kind==NativeKind::master;}
  bool accepts(bool master)const{return !instrument&&(master||!suite());}
};
inline static constexpr NativePlugin nativeList[]={
 {"Crown Guitar","Guitar","Guitar",NativeKind::strings,-3,0,true,"KingKStudio"},
 {"Crown Bass","Bass","Bass",NativeKind::strings,-4,0,true,"KingKStudio"},
 {"Double-Tracked Guitar","Guitar","Double",NativeKind::strings,-5,0,true,"KingKStudio"},
 {"KingKGuitar","Guitar amp","KKG",NativeKind::module,0,0xb7d2cd63,false,"KingK Audio"},
 {"KingKDrums","Drums","KKD",NativeKind::module,0,0xb7d2ca63,true,"KingK Audio"},
 {"KingKVox","Vocals","KKV",NativeKind::module,0,0xb7d2dc63,false,"KingKVox"},
 {"KingKBass","Bass amp","KKB",NativeKind::module,0,0xb7d2c863,false,"KingK Audio"},
 {"Crown Engineer","Mixing","Engineer",NativeKind::engineer,0,0,false,"KingKStudio"},
 {"Crown Master","Mastering","Master",NativeKind::master,0,0,false,"KingKStudio"},
 {"Crown Compressor","Dynamics","Compressor",NativeKind::module,0,0xb3ca5cc8,false,"KingKStudio"},
 {"Crown Reverb","Reverb","Reverb",NativeKind::reverb,0,0x43723036,false,"KingKStudio"},
 {"Crown Delay","Delay","Delay",NativeKind::delay,0,0x43643036,false,"KingKStudio"},
 {"Tiara EQ","Equalizer","Royal0",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Sceptre Saturator","Saturation","Royal1",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Royal Gate","Gate","Royal2",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Regalia De-Esser","De-essing","Royal3",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Monarch Pitch","Pitch","Royal4",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Majesty Vox Leveler","Leveling","Royal5",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Sovereign Denoiser","Noise reduction","Royal6",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Dynasty Half-Time","Time effects","Royal7",NativeKind::royal,0,0,false,"KingKStudio"},
 {"Imperial Limiter","Limiting","Royal8",NativeKind::royal,0,0,false,"KingKStudio"}
};
inline static constexpr const char* families[]={"Crown Instruments","KK Instruments & Plugins","Crown Suite"};
bool pluginsPage=true;
std::map<int,Image> previewImages;
Array<int> previews;
std::map<String,Image> thirdImages;
StringArray thirdExpanded,thirdAttempted,thirdRequested;
bool thirdParty(const PluginDescription& d)const{
 return nativeOf(d)<0&&!RoyalFX::matches(d)&&!SpaceFX::matches(d)&&
        !d.manufacturerName.startsWithIgnoreCase("KingK")&&!d.manufacturerName.startsWithIgnoreCase("Crown");
}
File thirdPreviewFile(const String& id)const{
 return root().getChildFile("PluginPreviews/ThirdParty").getChildFile(String::toHexString(id.hashCode64())+".png");
}
Image thirdPreview(const PluginDescription& d){
 auto id=Preferences09::key(d);auto it=thirdImages.find(id);
 if(it!=thirdImages.end())return it->second;
 return thirdImages[id]=ImageFileFormat::loadFrom(thirdPreviewFile(id));
}
bool thirdEntry(const Entry& e)const{
 return e.plugin>=0&&e.native<0&&thirdParty(catalog[e.plugin]);
}

Image previewImage(int n){
 auto it=previewImages.find(n);
 if(it!=previewImages.end())return it->second;
 auto file=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("PluginPreviews")
           .getChildFile(String(nativeList[n].image)+".png");
 return previewImages[n]=ImageFileFormat::loadFrom(file);
}
int rowPixels(int i){
 auto n=entries[i].native;
 if(pluginsPage&&showThumbnails&&thirdEntry(entries[i])){
   auto& d=catalog[entries[i].plugin];auto id=Preferences09::key(d);
   auto im=thirdPreview(d);
   if(im.isValid())return 29+roundToInt(jmax(1,bw-30)*double(im.getHeight())/im.getWidth());
 }
 if(!pluginsPage||!showThumbnails||n<0)return 23;
 auto im=previewImage(n);
 return im.isValid()?29+roundToInt((bw-30)*double(im.getHeight())/im.getWidth()):23;
}
int browserIndex(int y){
 if(y<190)return int(entries.size());
 for(int i=scroll;i<int(entries.size());++i)if((y-=rowPixels(i))<190)return i;
 return int(entries.size());
}
int browserEnd(){
 int i=int(entries.size()),left=getHeight()-270;
 if(!pluginsPage)return jmax(0,i-packRows());
 while(i>0&&(left-=rowPixels(i-1))>=0)--i;
 return jmin(i,jmax(0,int(entries.size())-1));
}
bool previewArrow(int i,int x,int y){
 if(!showThumbnails||x>32+entries[i].depth*10)return false;
 if(entries[i].native<0){
   if(!thirdEntry(entries[i]))return false;
   for(int k=scroll;k<i;++k)y-=rowPixels(k);
   if(y>=213)return false;
   auto& d=catalog[entries[i].plugin];auto id=Preferences09::key(d);
   if(thirdExpanded.contains(id))thirdExpanded.removeString(id);
   else if(thirdPreview(d).isValid())thirdExpanded.add(id);
   else return false;
   repaint();return true;
 }
 for(int k=scroll;k<i;++k)y-=rowPixels(k);
 if(y>=213)return false;
 int n=entries[i].native;
 if(previews.contains(n))previews.removeFirstMatchingValue(n);
 else if(previewImage(n).isValid())previews.add(n);
 else message="Preview unavailable";
 repaint();return true;
}
int sortNative=0;
StringArray foldedNative{families[0],families[1],families[2]};
void resetBrowserFolders(){
 expanded.clear();foldedNative.clear();for(auto f:families)foldedNative.add(f);
 previews.clear();thirdExpanded.clear();pluginsPage=true;scroll=0;search.setText({},false);
}
int nativeOf(const PluginDescription& d)const{
 for(int n=0;n<int(std::size(nativeList));++n){
  auto& p=nativeList[n];
  if(p.uid&&p.uid==uint32(d.uniqueId)&&d.name==p.name&&p.instrument==d.isInstrument&&
     (p.kind!=NativeKind::module||File(d.fileOrIdentifier)==standard(p.name)))return n;
 }
 return -1;
}
Entry nativeEntry(int n){
 auto& p=nativeList[n];Entry e{{},1,"Suite",-1,-1,n};
 if(p.kind==NativeKind::strings){
   for(int k=0;k<patchCount;++k)if(patches[k].program==p.program)e.factory=k;
 }else if(p.kind==NativeKind::module){
   for(int k=0;k<int(catalog.size());++k)if(nativeOf(catalog[k])==n&&!blocked(catalog[k])){
     e.plugin=k;e.f=File(catalog[k].fileOrIdentifier);break;
   }
 }
 return e;
}
String nativeIdentity(const Entry& e,bool favorite=false){
 if(e.factory>=0)return nativeKey(e.factory);
 if(e.plugin>=0)return favorite?e.f.getFullPathName():Preferences09::key(catalog[e.plugin]);
 return "suite:"+String(nativeList[e.native].image);
}
std::vector<Entry> nativeEntries(int family,String query,int destination=-1){
 std::vector<Entry> result;
 for(int i=0;i<int(std::size(nativeList));++i){
   auto& p=nativeList[i];
   if(p.program==-5)continue;
   if(p.suite())continue; // Keep descriptors for legacy project recall.
   if(p.category()!=family||(destination>=0&&!p.accepts(destination==1)))continue;
   auto e=nativeEntry(i);
   if(p.kind==NativeKind::module&&(e.plugin<0||!e.f.exists()))continue;
   if(p.kind==NativeKind::strings&&e.factory<0)continue;
   if(query.isNotEmpty()&&!(String(p.name)+" "+p.type+" "+p.maker+" "+families[family]+
      (p.instrument?" Instrument ":" Effect ")+nativeIdentity(e)+(e.plugin<0?String():" "+prefs09.get(catalog[e.plugin]).tags+" "+e.f.getFullPathName())).containsIgnoreCase(query))continue;
   result.push_back(e);
 }
 if(sortNative)std::stable_sort(result.begin(),result.end(),[this](auto a,auto b){
   auto key=[this](const NativePlugin& p){
     return (sortNative==2?String(p.maker):sortNative==3?String(p.instrument?"0":"1")+p.type:
             sortNative==4?String(p.instrument?"1":"0")+p.type:String())+" "+p.name;
   };
   return key(nativeList[a.native]).compareNatural(key(nativeList[b.native]))<0;
 });
 return result;
}
void nativeMenus(PopupMenu& m,bool master,String query={}){
 for(int f=0;f<3;++f){
   auto rows=nativeEntries(f,query,master?1:0);
   if(rows.empty())continue;
   PopupMenu sub;
   for(auto e:rows)sub.addItem(7000+e.native,nativeList[e.native].name);
   m.addSubMenu(families[f],sub);
 }
}
bool loadNative(int n,int j,int destination=-2){
 if(!isPositiveAndBelow(n,int(std::size(nativeList)))||job||recording())return false;
 auto& p=nativeList[n];auto entry=nativeEntry(n);
 if(p.suite()){
   if(j>-100)return false;
   showSuite(p.kind==NativeKind::master,-100-j);
   libraryUsed(nativeIdentity(entry));return true;
 }
 if(!p.accepts(j<=-100)||(destination==-2&&insertTarget(j).isEmpty()))return false;
 if(p.suite())showSuite(p.kind==NativeKind::master,-100-j);
 else if(p.kind==NativeKind::module){
   if(entry.plugin<0)return false;
   if(!installEffect(j,catalog[entry.plugin],destination))return false;
 }else if(p.kind==NativeKind::royal){
   if(!installEffect(j,RoyalFX::describe(RoyalFX::index(p.name)),destination))return false;
 }else if(!installEffect(j,SpaceFX::describe(p.kind==NativeKind::delay),destination))return false;
 if(p.suite()||j<=-100||entry.plugin<0)libraryUsed(nativeIdentity(entry));
 return true;
}
int draggingNative=-1;
struct NativeDrop {
 int channel=-2,row=-1;
 String occupied;
 std::shared_ptr<Rack> rack;
 bool valid()const{return channel>=-1&&row>=0;}
};
NativeDrop resolveNative(int n,int channel,int row=-1){
 bool master=channel==-1;
 if(job||recording()||!isPositiveAndBelow(n,int(std::size(nativeList)))||channel< -1||channel>=consoleCount())return {};
 auto& p=nativeList[n];if(!p.accepts(master))return {};
 auto rack=master?song.masterSpace:channel<int(song.lanes.size())?song.lanes[channel].rack:nullptr;
 int count=rack?int(rack->slots.size()):0;
 if(p.suite()){
   return {};
 }
 if(row<0)row=master?freeMasterRow():count;
 if(!isPositiveAndBelow(row,master?10:9))return {};
 int at=master?song.rowIndex(row):(rack?rack->mixerIndex(row):-1);
 String old;
 if(master&&row==song.guardRow())old="Master limiter";
 else if(isPositiveAndBelow(at,count)){
   if(rack->slots[at]->desc.isInstrument)return {};
   old=rack->slots[at]->token;
 }
 return {channel,row,old,rack};
}
NativeDrop nativeAt(int n,Point<int> pt){
 auto target=consoleTarget(pt);
 if(target.first>=-1)return resolveNative(n,target.first,target.second);
 auto* hit=getComponentAt(pt);auto& body=windows[1].body;
 if(!hit||(hit!=&body&&!body.isParentOf(hit)))return {};
 for(auto* c=hit;c&&c!=&body;c=c->getParentComponent()){
   auto tag=c->getComponentID();
   if(tag.startsWith("insert:"))return resolveNative(n,masterSelected||!projectLoaded()?-1:chosen,tag.substring(7).getIntValue());
 }
 auto local=body.getLocalPoint(this,pt);
 if(local.y<192||local.x<0||local.x>=(visible+1)*strip)return {};
 int k=local.x/strip;if(!k)return resolveNative(n,-1);
 auto layout=mixerLayout();int pos=bankStart+k-1;
 return resolveNative(n,pos<int(layout.size())?layout[pos]:pos);
}
bool commitNative(int n,const NativeDrop& target,bool approved){
 if(!target.valid()||(!approved&&target.occupied.isNotEmpty()))return false;
 auto check=resolveNative(n,target.channel,target.row);
 if(!check.valid()||check.rack!=target.rack||check.occupied!=target.occupied||check.row!=target.row)return false;
 int at=target.rack?target.rack->mixerIndex(target.row):-1;
 int index=at>=0?at:target.rack?int(target.rack->slots.size()):0;
 return loadNative(n,target.channel<0?-100-target.row:index,target.channel);
}
void dropNative(int n,NativeDrop t){
 if(!t.valid()){message="Choose a compatible mixer destination";return;}
 if(t.occupied.isEmpty()){commitNative(n,t,false);return;}
 auto* a=new AlertWindow("Replace insert?","Replace insert "+String(t.row+1)+" on "+
    (t.channel<0?String("Master"):song.lanes[t.channel].name)+" with "+nativeList[n].name+"?",MessageBoxIconType::QuestionIcon,this);
 a->addButton("Replace",1);a->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
 a->enterModalState(true,ModalCallbackFunction::create([w=Component::SafePointer<Desk>(this),n,t](int result){
   if(w&&result==1)w->commitNative(n,t,true);
 }),true);
}
void openNative(int n){
 auto& p=nativeList[n];auto e=nativeEntry(n);
 if(p.instrument){
   if(e.factory>=0)addFactory(e.factory);
   else if(e.plugin>=0){remember();insertFx(catalog[e.plugin]);}
   return;
 }
 bool master=p.suite()||masterSelected||!projectLoaded();
 int slot=master?freeMasterRow():int(lane().rack->slots.size());
 if(p.suite())slot=p.kind==NativeKind::master?8:0;
 if(slot<0||slot>=9){message="No free insert";return;}
 loadNative(n,master?-100-slot:slot);
}
void contentBrowserGroups(){
 String query=search.getText().trim();
 auto packs=packRoots();auto factory=factoryRoot();
 for(auto name:{"808s","Bass","Claps","Custom Packs","Cymbals","Drums","Hi-Hats","Instruments"}){
   std::vector<File> dirs;
   auto add=[&](File f){if(f.isDirectory()&&std::find(dirs.begin(),dirs.end(),f)==dirs.end())dirs.push_back(f);};
   for(auto p:packs)add(p.getChildFile(name));
   if(String(name)=="Instruments"){add(factory.getChildFile("Instrument One-shots"));add(factory.getChildFile("Synth One-shots"));}
   else if(String(name)=="Drums"){for(auto n:{"Kicks","Snares","Toms","Percussion"})add(factory.getChildFile(n));}
   else add(factory.getChildFile(name));
   if(dirs.empty())continue;
   String group="Samples / "+String(name);
   int before=int(entries.size());entries.push_back({{},0,group});
   if(expanded.contains(group)||query.isNotEmpty()){
     for(auto f:dirs)listFiles(f,1);
     if(query.isNotEmpty()&&int(entries.size())==before+1)entries.pop_back();
   }
 }
 String group="Project locations";int before=int(entries.size());entries.push_back({{},0,group});
 if(expanded.contains(group)||query.isNotEmpty()){
   std::vector<File> seen;
   auto folder=[&](File f){if(!f.isDirectory()||std::find(seen.begin(),seen.end(),f)!=seen.end())return;
     seen.push_back(f);if(query.isEmpty()||f.getFullPathName().containsIgnoreCase(query))entries.push_back({f,1});
     if(expanded.contains(f.getFullPathName())||query.isNotEmpty())listFiles(f,2);
   };
   for(auto r:contentRoots()){
     for(auto n:{"Projects","Templates","Recovery"})folder(r.getChildFile(n));
     for(auto f:r.findChildFiles(File::findFiles,false,"*.kks"))
       if(query.isEmpty()||f.getFileName().containsIgnoreCase(query))entries.push_back({f,1});
   }
   if(query.isNotEmpty()&&int(entries.size())==before+1)entries.pop_back();
 }
}
void nativeTree(){
 String query=search.getText().trim();
 for(int f=0;f<3;++f){
   auto rows=nativeEntries(f,query);
   if(rows.empty())continue;
   entries.push_back({{},0,families[f]});
   if(query.isNotEmpty()||!foldedNative.contains(families[f]))entries.insert(entries.end(),rows.begin(),rows.end());
 }
 String userFolder="User Plugins",queryUser=search.getText().trim();
 std::map<String,Entry> userRows;
 for(int i=0;i<int(catalog.size());++i){
   auto& d=catalog[i];if(!thirdParty(d)||blocked(d)||legacyStrings(d))continue;
   if(queryUser.isNotEmpty()&&!(d.name+" "+d.manufacturerName+" "+d.category).containsIgnoreCase(queryUser))continue;
   userRows.emplace(Preferences09::key(d),Entry{File(d.fileOrIdentifier),1,"Registered",i});
 }
 if(!userRows.empty()){
   entries.push_back({{},0,userFolder});
   if(expanded.contains(userFolder)||queryUser.isNotEmpty()){
     std::vector<Entry> rows;for(auto& pair:userRows)rows.push_back(pair.second);
     std::sort(rows.begin(),rows.end(),[this](auto& a,auto& b){return catalog[a.plugin].name.compareNatural(catalog[b.plugin].name)<0;});
     entries.insert(entries.end(),rows.begin(),rows.end());
   }
 }
 pluginLibrary();
 entries.push_back({{},0,"Expand Your Studio"});
 entries.push_back({{},0,"Manage Plugins..."});
 contentBrowserGroups();
}
void sortingMenu(){
 PopupMenu m;int i=0;
 for(auto label:{"Suite order","Name","Manufacturer","Instrument type","Effect type"}){
   ++i;m.addItem(i,label,true,sortNative==i-1);
 }
 m.addSeparator();m.addItem(6,"Manage Plugins...");
 menu(m,[this](int n){if(n==6)managePlugins();else{sortNative=n-1;tree();}});
}

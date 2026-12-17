// Included in Desk. Collections carry opaque plug-in states only, never sample media.
struct CrownShelf final : Component, ListBoxModel {
  File root, index;
  String identity;
  TextEditor search;
  ComboBox filter;
  TextButton star{"Favorite"},load{"Recall"},locate{"Show folder"};
  ListBox list{"Crown presets",this};
  StringArray favorites,recent;
  Array<File> rows;
  std::function<void(File)> use;
  CrownShelf(File dir,String id,std::function<void(File)> action)
    : root(dir),index(dir.getChildFile("Shelf.xml")),identity(id),use(action){
    if(auto doc=parseXML(index)){
      for(auto* e:doc->getChildIterator()){
        auto key=e->getStringAttribute("path");
        if(e->hasTagName("Favorite"))favorites.addIfNotAlreadyThere(key);
        if(e->hasTagName("Recent"))recent.addIfNotAlreadyThere(key);
      }
    }
    for(Component* c:std::initializer_list<Component*>{&search,&filter,&list,&star,&load,&locate})addAndMakeVisible(c);
    filter.addItemList({"User presets","Favorites","Recent"},1);
    filter.setSelectedId(1,dontSendNotification);
    search.setTextToShowWhenEmpty("Search name or category",Colours::grey);
    filter.onChange=search.onTextChange=[this]{refresh();};
    star.onClick=[this]{
      auto file=rows[list.getSelectedRow()]; if(file==File())return;
      auto key=file.getRelativePathFrom(root);
      if(favorites.contains(key))favorites.removeString(key);else favorites.add(key);
      saveIndex();refresh();
    };
    load.onClick=[this]{recall(list.getSelectedRow());};
    locate.onClick=[this]{root.revealToUser();};
    list.setRowHeight(26);
    setSize(410,312);refresh();
  }
  ~CrownShelf() override{list.setModel(nullptr);}
  void saveIndex(){
    XmlElement doc("Shelf");
    for(auto& key:favorites)doc.createNewChildElement("Favorite")->setAttribute("path",key);
    for(auto& key:recent)doc.createNewChildElement("Recent")->setAttribute("path",key);
    doc.writeTo(index);
  }
  void refresh(){
    rows.clear();list.deselectAllRows();
    auto files=root.findChildFiles(File::findFiles,true,"*.kkstate",File::FollowSymlinks::no);
    files.sort();
    for(auto f:files){
      auto key=f.getRelativePathFrom(root);
      if(!key.containsIgnoreCase(search.getText())||(filter.getSelectedId()==2&&!favorites.contains(key)))continue;
      if(filter.getSelectedId()!=3)rows.add(f);
    }
    if(filter.getSelectedId()==3)for(auto& key:recent)
      if(key.containsIgnoreCase(search.getText())&&files.contains(root.getChildFile(key)))rows.add(root.getChildFile(key));
    list.updateContent();list.repaint();
    load.setEnabled(false);star.setEnabled(false);
    if(rows.size())list.selectRow(0);
  }
  void selectedRowsChanged(int i) override{
    bool valid=isPositiveAndBelow(i,rows.size());
    load.setEnabled(valid);star.setEnabled(valid);
    if(valid)star.setButtonText(favorites.contains(rows[i].getRelativePathFrom(root))?"Unfavorite":"Favorite");
  }
  void recall(int i){
    if(!isPositiveAndBelow(i,rows.size()))return;
    auto f=rows[i];auto key=f.getRelativePathFrom(root);
    auto doc=parseXML(f);
    if(!doc||doc->getStringAttribute("plugin")!=identity){load.setButtonText("Wrong / missing");return;}
    recent.removeString(key);recent.insert(0,key);while(recent.size()>20)recent.remove(20);
    saveIndex();use(f);
    if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();
  }
  int getNumRows() override{return rows.size();}
  void listBoxItemDoubleClicked(int i,const MouseEvent&)override{recall(i);}
  void paintListBoxItem(int i,Graphics& g,int w,int h,bool selected)override{
    if(!isPositiveAndBelow(i,rows.size()))return;
    if(selected)g.fillAll(findColour(TextButton::buttonOnColourId));
    auto key=rows[i].getRelativePathFrom(root);
    g.setColour(findColour(ListBox::textColourId));g.drawText((favorites.contains(key)?"*  ":"    ")+key.dropLastCharacters(8),4,0,w-8,h,Justification::centredLeft);
  }
  void resized()override{
    search.setBounds(6,6,248,28);filter.setBounds(260,6,144,28);list.setBounds(6,40,398,230);
    star.setBounds(6,277,110,28);locate.setBounds(122,277,126,28);load.setBounds(254,277,150,28);
  }
  static bool pack(File dir,String id,File dest){
    XmlElement archive("CrownCollection");archive.setAttribute("plugin",id);
    for(auto f:dir.findChildFiles(File::findFiles,true,"*.kkstate",File::FollowSymlinks::no)){
      if(f.getSize()>16*1024*1024)return false;
      auto doc=parseXML(f);
      if(!doc||!doc->hasTagName("CrownPreset")||doc->getStringAttribute("plugin")!=id)continue;
      doc->setAttribute("label",f.getFileNameWithoutExtension());
      doc->setAttribute("category",f.getParentDirectory()==dir?String():f.getParentDirectory().getFileName());
      archive.addChildElement(doc.release());
    }
    return archive.getNumChildElements()&&archive.writeTo(dest);
  }
  static int unpack(File src,String id,File root){
    if(src.getSize()>64*1024*1024)return -1;
    auto doc=parseXML(src);
    if(!doc||!doc->hasTagName("CrownCollection")||doc->getStringAttribute("plugin")!=id||doc->getNumChildElements()>2048)return -1;
    auto dir=root.getNonexistentChildFile("Imported","",true);
    int count=0;
    for(auto* e:doc->getChildIterator()){
      MemoryBlock bytes;
      if(!e->hasTagName("CrownPreset")||e->getStringAttribute("plugin")!=id||
         !bytes.fromBase64Encoding(e->getStringAttribute("data"))||!bytes.getSize())return -1;
    }
    for(auto* e:doc->getChildIterator()){
      auto name=File::createLegalFileName(e->getStringAttribute("label")).substring(0,80);
      auto category=File::createLegalFileName(e->getStringAttribute("category")).substring(0,64);
      auto parent=category.isEmpty()?dir:dir.getChildFile("Group - "+category);
      if(!parent.createDirectory().wasOk()||!e->writeTo(parent.getNonexistentChildFile("Preset - "+name,".kkstate",true)))return -1;
      ++count;
    }
    return count;
  }
};

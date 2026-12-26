#pragma once
inline int guitarNullCheck(const juce::File& project,const juce::File& home){
  using namespace kks;using namespace juce;
  String log;int errors=0,checked=0;
  auto doc=XmlDocument::parse(project);
  if(!doc)return 1;
  for(auto* insert:doc->getChildWithTagNameIterator("Track")){
    for(auto* slot:insert->getChildWithTagNameIterator("Insert")){
      auto* xml=slot->getChildByName("PLUGIN");
      if(!xml||xml->getStringAttribute("name")!="KingKGuitar")continue;
      PluginDescription desc;
      if(!desc.loadFromXml(*xml)){++errors;continue;}
      Slot original,candidate;original.desc=candidate.desc=desc;
      candidate.desc.fileOrIdentifier=standard("KingKGuitar").getFullPathName();
      bool stateOk=original.state.fromBase64Encoding(slot->getStringAttribute("state"));
      candidate.state=original.state;
      if(!stateOk||!original.load(44100)||!candidate.load(44100)){++errors;log+="FAIL load\n";continue;}
      Buffer a(2,192),b(2,192);MidiBuffer ma,mb;
      double energy=0,err=0;float peak=0;
      for(int block=0;block<100;++block){
        for(int i=0;i<192;++i){
          int frame=block*192+i;
          float l=.12f*std::sin(frame*.043f)+.03f*std::sin(frame*.137f);
          float r=block<50?l:.11f*std::sin(frame*.057f);
          a.setSample(0,i,l);a.setSample(1,i,r);
        }
        b.makeCopyOf(a);ma.clear();mb.clear();
        original.plugin->processBlock(a,ma);candidate.plugin->processBlock(b,mb);
        for(int c=0;c<2;++c)for(int i=0;i<192;++i){
          float v=a.getSample(c,i),d=v-b.getSample(c,i);
          energy+=double(v)*v;err+=double(d)*d;peak=jmax(peak,std::abs(d));
        }
      }
      double relative=std::sqrt(err/jmax(1.e-20,energy));
      bool pass=std::isfinite(relative)&&relative<1.e-4&&peak<2.e-4f;
      log+=(pass?"PASS ":"FAIL ")+insert->getStringAttribute("name")+" relative="+String(relative,9)+" peak="+String(peak,9)+"\n";
      errors+=!pass;++checked;
    }
  }
  if(!checked){++errors;log+="FAIL no guitar instances\n";}
  home.getChildFile("Guitar-null.txt").replaceWithText(log);return errors;
}

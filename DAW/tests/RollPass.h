{
  auto& r=u.roll;auto ch=r.active();r.group.clear();
  for(auto v:ch)if(v.hasType("Note"))r.group.add(v);
  if(r.group.size()!=2)test(false,"selection setup");
  else{
    auto v=r.group[0];r.legato();test(double(v["length"])==3,"legato next onset");
    u.bank.undo.undo();test(double(v["length"])==2.75,"legato undo");
    u.bank.undo.redo();test(double(v["length"])==3,"legato redo");u.bank.undo.undo();
    kks::PatternEditor::Recipe recipe;recipe.velocity=81;
    for(int i=1;i<=4;i++){recipe.order=i;auto a=r.generate(r.group,true,recipe,33);test(a.size()>2&&int(a[0]["velocity"])==81&&double(a[1]["beat"])==.25,"arp "+String(i));}
    recipe.intensity=0;test(r.generate(r.group,false,recipe,55)[0].isEquivalentTo(v),"randomizer zero intensity");
    v.setProperty("delta",7,nullptr);v.setProperty("span",.5,nullptr);v.setProperty("bendLimit",12,nullptr);
    r.saveHighlight(.5,2);auto cue=u.patternCue();
    test(cue.inPoint==.25&&cue.outPoint==1.&&cue.rangeOnly,"piano time range");
    kks::MixGraph g;g.build(cue,u.lib);bool curve=false;
    for(auto& channel:g.channels)for(auto& hit:channel->hits)if(hit.delta==7){
      MidiBuffer m;hit.express(m,true,0,24000,512,48000);kks::Strings synth(-3);
      for(auto msg:m)synth.event(msg.getMessage(),24,1);
      curve=hit.pitchAt(.125)==3.5&&synth.noteBend[53]>0&&synth.noteBend[54]==0;
    }
    test(curve,"per-key expression and interpolation");
    for(auto name:{"delta","span","bendLimit"})v.removeProperty(name,nullptr);
    r.saveHighlight(0,0);r.group.clear();
    auto old=r.getBounds();r.setSize(800,410);r.ranges();
    auto original=r.steps();r.scrollBarMoved(&r.horizontal,32);
    test(r.first==32&&r.horizontal.getRangeLimit().getEnd()>48&&original==r.steps(),"explore beyond pattern without changing loop");
    auto hit=mouse(r.left()+2*r.width(),87,r.left()+2*r.width());
    r.mouseDown(hit);r.mouseUp(hit);
    test(r.steps()>=48&&double(ch.getChild(ch.getNumChildren()-1)["beat"])==8.5,"place on measure three / grow");
    u.bank.undo.undo();test(r.steps()==original&&ch.getNumChildren()==2,"undo expansion with note");
    r.autoFollow=false;r.follow(0);test(r.first==32,"follow off");r.autoFollow=true;r.follow(1);
    test(r.first==0,"follow on");r.setBounds(old);r.group.clear();r.focus={};
  }
}

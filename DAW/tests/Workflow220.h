if(SystemStats::getEnvironmentVariable("KKS_CYCLES","")=="1"){
 s.lanes.reserve(32);s.lanes[1].start=0;s.lanes[1].clipGain=-18;
 auto pat=u.beat.pattern;pat.setProperty("steps",2880,nullptr);
 auto add=[&](int key,int pitch){
   auto& l=s.lanes.emplace_back();l.sound.id=key;l.kind="instrument";
   ValueTree v("Channel");pat.getChildWithName("Channels").appendChild(v,nullptr);
   v.setProperty("instrument",l.rack->id,nullptr);
   for(int i=0;i<720;++i)u.bank.addNote(v,pitch+i%3,i*.5,.48,90);
 };
 auto plugin=[&](String name){
   auto fx=s.lanes.back().rack->slots.emplace_back(std::make_shared<kks::Slot>());
   fx->desc=kks::description(kks::standard(name));
   test(fx->load(48000),name+" "+fx->error);
 };
 add(kks::patchCount-2,35);plugin("KingKBass");
 add(-1,36);plugin("KingKDrums");
 for(bool delay:{false,true}){
   auto fx=s.lanes[1].rack->slots.emplace_back(std::make_shared<kks::Slot>());
   fx->desc=kks::SpaceFX::describe(delay);test(fx->load(48000),"space");
 }
 for(int i=0;i<12;++i){auto& l=s.lanes.emplace_back(src);l.rack=std::make_shared<kks::Rack>();l.playlistRow=i+1;l.clipGain=-30;}
 s.clips.push_back({pat["id"].toString(),0,0,180,false});u.changed();u.seekPosition(.05);
 auto stamp=[] {return Time::getMillisecondCounterHiRes();};
 double audio=0;
 int observed=0;auto pump=[&](int blocks){observed+=blocks;
   float high=0;auto t=stamp();
   for(int b=0;b<blocks;++b){e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});high=jmax(high,out.getMagnitude(0,480));}
   audio+=stamp()-t;return high;
 };
 pump(700);e.auditionEditor=true;pump(1);test(e.quietSamples<=480,"editor wakes");e.auditionEditor=false;pump(510);audio=0;pump(500);double idle=audio/500;
 {float edge=0,peak=0,tailPeak=0;int swaps=0;double play=0,stop=0;auto stable=e.publishedGraph;observed=0;audio=0; for(int i=0;i<85;i++){
   auto* old=e.graph.channels.front().get();
   auto t=stamp();u.run();play+=stamp()-t;swaps+=old!=e.graph.channels.front().get();
   peak=jmax(peak,pump(18));float prev=out.getSample(0,479);t=stamp();u.run();stop+=stamp()-t;
   tailPeak=jmax(tailPeak,pump(1));edge=jmax(edge,std::abs(prev-out.getSample(0,0)));pump(5);
   if(i==4||i==24||i==44||i==64||i==84){
     int count=i==4?5:20,voices=0,queued=e.pending.getNumEvents();
     for(auto& c:e.graph.channels){
       queued+=c->midi.getNumEvents();
       if(c->player&&c->player->strings)for(auto& v:c->player->strings->voices)voices+=v.region!=nullptr;
     }
     log.appendText(String(i+1)+" swaps "+String(swaps)+" playMs "+String(play/count,3)+" stopMs "+String(stop/count,3)+" blockMs "+String(audio/observed,4)+" pending "+String(queued)+" voices "+String(voices)+" stopJump "+String(edge,5)+" peak "+String(peak,4)+" tail "+String(tailPeak,5)+"\n");
     test(!queued&&!voices&&!swaps&&tailPeak>0&&peak>.001f&&std::abs(e.cursor.load()-.05)<.00001&&!e.playing,"audio/anchor");
     swaps=observed=0;play=stop=audio=0;peak=tailPeak=0;
   }
 }
test(stable==e.publishedGraph,"85 unchanged cycles");} u.run();pump(10);auto gen=e.publishedGraph;auto* original=e.graph.channels[2].get();auto t=stamp();
 for(int i=0;i<12;++i){u.chosen=4+i;u.splitAt(.35);}
 double elapsed=stamp()-t;audio=0;pump(120);
 log.appendText("idle ms/block "+String(idle,5)+" slice ms "+String(elapsed,2)+" swaps "+String((int)(e.publishedGraph-gen))+" play ms/block "+String(audio/120,4)+" lanes "+String((int)s.lanes.size())+"\n");
 u.run();pump(1200);audio=0;pump(500);log.appendText("post idle ms/block "+String(audio/500,5)+"\n");
 test(s.lanes.size()==28&&e.publishedGraph==gen+12,"12 audio slices / one publish each");
 test(original==e.graph.channels[2].get()&&e.graph.channels[4]->lane.trim==.35-src.start&&e.graph.channels[16]->lane.start==.35,"unchanged instrument graph and slice placement");
 test(e.graph.canSleep&&e.quietSamples>=240000,"idle sleep after tails");
 u.timerCallback();u.idleTick=0;
 for(int tick=0;tick<5;++tick)u.timerCallback();
 test(u.idleTick==5,"idle repaint throttled");u.timerCallback();test(u.idleTick==0,"sixth idle refresh");
 e.pianoKey(36,true,{},3);test(pump(4)>.001f,"KKD MIDI wakes sleeping graph");e.pianoKey(36,false,{},3);
 pump(1200);test(e.quietSamples>=240000,"sleep after audition");
 e.monitorStrip=4;e.monitor=true;e.audioDeviceIOCallbackWithContext(in.getArrayOfReadPointers(),2,out.getArrayOfWritePointers(),2,480,{});
 test(out.getMagnitude(0,480)>.001f,"monitor wake");e.monitor=false;
 u.run();test(pump(6)>.001f,"play wake");u.run();
 AudioProcessLoadMeasurer load;load.reset(48000,480);
 for(double ms:{1.,9.,11.,12.,4.})load.registerRenderTime(ms,480);
 test(load.getXRunCount()==2,"two late blocks out of five");
 // Simulate the device's callback lock while slicing, including lock wait in each deadline.
 u.seekPosition(.05);u.run();
 std::atomic<int> blocks{0};double worst=0;
 load.reset(48000,480);
 std::thread device([&]{
   for(int i=0;i<40;i++){
     auto before=stamp();
     {const ScopedLock lock(e.devices.getAudioCallbackLock());
      e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});}
     double ms=stamp()-before;worst=jmax(worst,ms);load.registerRenderTime(ms,480);++blocks;
     Thread::sleep(jmax(1,10-roundToInt(ms)));
   }
 });
 for(int i=0;i<12;i++){
   while(blocks<1+2*i)Thread::sleep(1);
   u.chosen=4+i;u.splitAt(.22);
 }
 device.join();u.run();
 log.appendText("Concurrent slicing 40 callbacks / late "+String(load.getXRunCount())+" / max ms "+String(worst,4)+"\n");
 test(load.getXRunCount()==0,"slice deadlines");test(s.lanes.size()==40&&blocks==40,"concurrent rendering");
 auto rackFile=dir.getChildFile("test.kksrack");u.chosen=1;
 auto& l=s.lanes[1];l.eq.bands[0].db=4;l.rack->slots[0]->bypass=true;
 l.rack->slots[1]->plugin->getParameters()[0]->setValue(.37f);
 auto expectedParam=l.rack->slots[1]->plugin->getParameters()[0]->getValue();
 auto channelFile=dir.getChildFile("portable.kksrack");
 test(u.saveRackPreset(channelFile,false),"portable save");
 test(u.saveRackPreset(rackFile,false),"rack save");
 auto saved=l.rack;l.rack=std::make_shared<kks::Rack>();l.eq={};l.gain=-9;l.pan=.5f;l.mute=true;
 auto ident=l.rack->id;auto bus=l.bus;
 test(u.loadRackPreset(rackFile,false)&&l.rack->id==ident&&l.bus==bus&&l.gain==-9&&l.pan==.5f&&l.mute&&l.eq.bands[0].db==4&&l.rack->slots.size()==2&&l.rack->slots[0]->bypass&&l.rack->slots[1]->desc.name==saved->slots[1]->desc.name,"rack recall and routing");
 u.history(false);test(s.lanes[1].rack->slots.empty(),"undo rack");
 u.history(true);test(s.lanes[1].rack->slots.size()==2,"redo rack");
 s.guard.ceiling=-3;s.eq.bands[1].db=3;
 s.masterSpace=s.lanes[1].rack;s.masterRows[s.masterSpace->slots[0]->token]=3;s.masterRows[s.masterSpace->slots[1]->token]=5;
 test(u.saveRackPreset(rackFile,true),"master save");s.guard.ceiling=-1;s.eq={};
 test(u.loadRackPreset(rackFile,true)&&s.guard.ceiling==-3&&s.eq.bands[1].db==3,"master recall");
 u.history(false);test(s.guard.ceiling==-1,"master undo");u.history(true);test(s.guard.ceiling==-3,"master redo");
 PopupMenu rackMenu;u.presetItems(rackMenu);
 PopupMenu::MenuItemIterator entries(rackMenu,true);int commands=0;
 while(entries.next()){auto& item=entries.getItem();if(item.itemID>=8101&&item.itemID<=8103&&item.isEnabled)commands|=1<<(item.itemID-8101);}
 test(commands==7,"rack menu IDs");
 auto& roll=u.roll;roll.setSize(814,507);
 auto dragDivider=[&](int y,int start){
   auto now=Time::getCurrentTime();
   return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(155,y),ModifierKeys(ModifierKeys::leftButtonModifier),1,0,0,0,0,&roll,&roll,now,Point<float>(155,start),now,1,y!=start);
 };
 int handle=roll.divider();roll.mouseDown(dragDivider(handle,handle));roll.mouseDrag(dragDivider(490,handle));roll.mouseUp(dragDivider(490,handle));
 test(roll.velocityPixels()==4,"velocity collapse");
 handle=roll.divider();roll.mouseDown(dragDivider(handle,handle));roll.mouseDrag(dragDivider(300,handle));roll.mouseUp(dragDivider(300,handle));
 test(roll.velocityPixels()>150,"velocity expand");
 int height=roll.velocitySize;u.saveLayout();roll.velocitySize=9;u.readLayout();test(roll.velocitySize==height,"velocity persistence");
 u.layout();u.drawPage();
 bool captions=true;for(auto& c:u.caption)captions&=c.isVisible()&&u.getLocalBounds().contains(c.getBounds())&&c.getWidth()==30;
 test(captions,"caption bounds");
 juce::Rectangle<int> snap,midiRect;
 for(auto* ctl:u.windows[3].body.getChildren())if(auto* b=dynamic_cast<Button*>(ctl)){
   if(b->getButtonText()=="Snap")snap=b->getBounds();
   if(b->getButtonText()=="Export MIDI")midiRect=b->getBounds();
 }
 test(!snap.isEmpty()&&!midiRect.isEmpty()&&snap.getY()==midiRect.getY()&&snap.getRight()<=midiRect.getX()&&midiRect.getX()-snap.getRight()<10,"Export MIDI beside Snap "+snap.toString()+" "+midiRect.toString());
 using Render=kks::Export;
 test(Render::safeName("CON.mp3")=="_CON"&&Render::safeName("A:B?.wav")=="A_B_"&&Render::tagError(3,"0",false).isNotEmpty()&&Render::tagError(5,"26",true).isNotEmpty(),"metadata and filename validation");
 kks::Song mix;src.bus.clear();src.start=0;src.rack=std::make_shared<kks::Rack>();mix.lanes={src};
 mix.master=0;mix.guard.enabled=false;
 test(Render::tagError(7,"artist",true).isNotEmpty()&&Render::tagError(7,"artist",false).isEmpty()&&Render::tagError(1,"a\nb",true).isNotEmpty(),"OGG copyright and multiline errors");
 u.job=std::make_unique<Render>(mix,dir,false,48000,24,0.);
 {
   kks::Desk::RenderProgress panel(u);u.job->progress=.5f;panel.tick();
   test(panel.isDraggable()&&panel.getWidth()*panel.getHeight()<.12*u.getWidth()*u.getHeight()&&panel.fraction==.5&&panel.status.getText().contains("50%")&&panel.status.getText().contains("ETA")&&panel.bar.findColour(ProgressBar::foregroundColourId)==u.skin.accent,"progress size theme ETA drag");
   panel.stopRender.onClick();test(u.job->threadShouldExit(),"cancel");
 }
 u.job.reset();
 for(int fmt=0;fmt<3;++fmt)for(int mode=0;mode<3;++mode){
   auto dest=dir.getChildFile("render"+String(fmt)+String(mode));
   Render job(mix,dest,mode==2,48000,24,0.);
   job.ogg=fmt==1;job.mp3=fmt==2;job.filename="Demo?";job.tag(0,"Studio 220");job.tag(3,"3");job.tag(5,"2026");
   if(mode==1){job.begin=.1;job.finish=.3;job.normalize=true;}
   job.run();auto files=dest.findChildFiles(File::findFiles,false,"*");
   bool ok=job.progress==1&&files.size()==(mode==2?2:1);
   for(auto f:files){
     AudioFormatManager fm;fm.registerBasicFormats();
     std::unique_ptr<AudioFormatReader> reader(fm.createReaderFor(f));
     if(!reader){ok=false;continue;}
     MemoryBlock bytes;f.loadFileAsData(bytes);auto* raw=static_cast<const unsigned char*>(bytes.getData());auto endBytes=raw+bytes.getSize();
     const char titleBytes[]="Studio 220";ok&=std::search(raw,endBytes,titleBytes,titleBytes+10)!=endBytes;
     if(fmt==2&&bytes.getSize()>10){
       int at=10+raw[9]+(raw[8]<<7)+(raw[7]<<14)+(raw[6]<<21);
       ok&=at+4<int(bytes.getSize())&&raw[at]==255&&(raw[at+2]>>4)==14;
     }
     int expected=mode==1?9600:24000;
     AudioBuffer<float> data(2,expected);reader->read(&data,0,expected,0,true,true);
     ok&=std::abs(reader->lengthInSamples-expected)<(fmt==2?3500:2)&&data.getMagnitude(0,expected)>.001f;
   }
   test(ok,String(fmt)+"/"+String(mode)+" "+job.result);
 }
 u.install(false,{});u.setMode(false);s=mix;u.chosen=0;u.changed();
 auto& target=s.lanes[0];target.solo=true;target.pan=-.2f;target.gain=-7;
 test(u.loadRackPreset(channelFile,false)&&target.solo&&target.pan==-.2f&&target.gain==-7&&target.rack->slots.size()==2&&std::abs(target.rack->slots[1]->plugin->getParameters()[0]->getValue()-expectedParam)<.001f,"portable channel state");
 test(u.loadRackPreset(rackFile,true)&&s.masterSpace->slots.size()==2&&s.masterRow(0)==3&&s.masterRow(1)==5&&s.masterSpace->slots[0]->bypass,"portable master order");
 auto invalid=parseXML(channelFile);auto* desc=invalid->getChildByName("Insert")->getFirstChildElement();
 desc->setAttribute("name","Unavailable222");desc->setAttribute("format","VST3");desc->setAttribute("file","Unavailable222.vst3");
 auto bad=dir.getChildFile("missing.kksrack");invalid->writeTo(bad);auto intact=target.rack;
 test(!u.loadRackPreset(bad,false)&&target.rack==intact&&u.message.contains("Restore"),"missing plugin preserves rack");
 s.masterSpace=std::make_shared<kks::Rack>();s.eq={};s.guard.enabled=false;s.master=0;
 s.clips.clear();s.lanes={src};s.lanes[0].bus.clear();s.lanes[0].start=0;s.lanes[0].rack=std::make_shared<kks::Rack>();
 u.changed();u.seekPosition(.06);
 pump(12);test(out.getMagnitude(0,480)==0,"flat probe starts silent");
 float playEdge=0,stopEdge=0,step=0;
 for(int i=0;i<12;++i){
   u.run();pump(1);playEdge=jmax(playEdge,std::abs(out.getSample(0,0)));
   for(int j=1;j<480;++j)step=jmax(step,std::abs(out.getSample(0,j)-out.getSample(0,j-1)));
   pump(4);float last=out.getSample(0,479);
   u.run();pump(1);stopEdge=jmax(stopEdge,std::abs(last-out.getSample(0,0)));
   for(int j=1;j<480;++j)step=jmax(step,std::abs(out.getSample(0,j)-out.getSample(0,j-1)));
   pump(2);
 }
 log.appendText("flat probe start "+String(playEdge,6)+" stop "+String(stopEdge,6)+" within "+String(step,6)+"\n");
 test(playEdge<.001f&&stopEdge<.001f&&step<.003f,"smooth flat edges");
 test(u.callbackOverruns(12,10)==2&&u.callbackOverruns(2,-1)==2&&u.callbackOverruns(0,1)==0,"driver counter separation");
 auto wave=src;wave.peaks={0.f,.5f,.25f,1.f,0.f};
 test(u.binPeak(wave,0,3)==1.f&&u.binPeak(wave,3,0)==1.f&&u.binPeak(wave,2,2)==.25f,"forward reverse waveform bins");
 auto clone=s.lanes[0];clone.rack=saved;u.cloneRack(clone);
 test(!e.suspended&&clone.rack!=saved&&clone.rack->slots.size()==2&&clone.rack->slots.back()->plugin,"rack clone resumes");
 u.chosen=0;s.lanes[0].fadeIn=.32;s.lanes[0].fadeOut=.23;u.changed();
 auto whole=s.lanes[0];auto revision=e.publishedGraph;
 u.splitAt(.2575);
 test(s.lanes.size()==2&&e.publishedGraph==revision+1&&u.transportReady(),"edited graph stamp");
 AudioBuffer<float> a(2,480),b(2,480);float delta=0;
 for(int i=0;i<50;++i){
   a.clear();b.clear();
   auto render=[&](AudioBuffer<float>& buf,kks::Lane& clip){kks::MixGraph::mix(buf,clip.data,clip.rate,clip.start,clip.length(),clip.offset,1,0,.01*i,48000,480,&clip);};
   render(a,whole);for(auto& ch:e.graph.channels)if(ch->lane.data)render(b,ch->lane);
   for(int c=0;c<2;++c)b.addFrom(c,0,a,c,0,480,-1);
   delta=jmax(delta,b.getMagnitude(0,480));
 }
 test(delta<1.e-5f,"split null error "+String(delta,8));u.history(false);test(s.lanes.size()==1,"undo split");
 s.lanes[0].rack=clone.rack;u.changed();auto oldRack=s.lanes[0].rack;u.chosen=0;u.splitAt(.2);
 test(s.lanes.size()==2&&s.lanes.back().rack!=oldRack&&s.lanes.back().rack->slots.size()==2&&e.graph.channels[1]->lane.rack==s.lanes.back().rack&&!e.suspended,"effect split fallback");
 setApplicationReturnValue(failures);quit();return;
}
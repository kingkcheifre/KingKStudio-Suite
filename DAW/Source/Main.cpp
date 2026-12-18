#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include "Desk.h"
#include "../tests/Checks.h"
#define NOMINMAX
#include <windows.h>
#undef MessageBox
bool kks::nativeEntry(const juce::String& file){
  auto h=LoadLibraryExW(file.toWideCharPointer(),nullptr,DONT_RESOLVE_DLL_REFERENCES);
  if(!h)return false;
  bool ok=GetProcAddress(h,"VSTPluginMain")!=nullptr;
  FreeLibrary(h);return ok;
}
using namespace juce;
struct StudioApp final : JUCEApplication {
  struct Splash : Component {
    Suite::Style skin;
    String stage;
    float amount = 0;
    void paint(Graphics &g) override {
      Colour gold(0xffefbd69);
      g.setGradientFill(ColourGradient(Colour(0xff292933), 0, 0, Colour(0xff0e0e14), 0, 276, false));
      g.fillAll();
      for (int i = 0; i < 276; i += 3) {
        g.setColour(Colour(0x08ffffff));
        g.drawHorizontalLine(i, 0, 540);
      }
      g.setColour(gold);
      g.drawImageWithin(kks::crownLogo(),230,5,80,80,RectanglePlacement::centred);
      g.setFont(skin.font(41, true));
      g.drawText("KINGK STUDIO", 0, 83, 540, 56, Justification::centred);
      g.setColour(Colours::white);
      g.setFont(skin.font(17));
      g.drawText("DIGITAL AUDIO WORKSTATION     /     EST. 2014", 0, 139, 540, 24, Justification::centred);
      g.drawText(stage, 38, 201, 380, 26, Justification::centredLeft);
      g.drawText(String("Crown ") + JUCE_APPLICATION_VERSION_STRING, 372, 201, 130, 26, Justification::centredRight);
      g.setColour(Colour(0xff41414c));
      g.fillRect(38, 234, 464, 3);
      g.setColour(gold);
      g.fillRect(38, 234, int(464 * amount), 3);
    }
    void status(String s, float f) {
      stage = s;
      amount = f;
      repaint();
      if (auto peer = getPeer())
        peer->performAnyPendingRepaintsNow();
    }
  };
  void launch(bool live) {
    auto hold = std::make_shared<Splash>();
    auto &splash = *hold;
    splash.setSize(540, 276);
    splash.addToDesktop(ComponentPeer::windowIsTemporary);
    splash.centreWithSize(540, 276);
    splash.setVisible(true);
    splash.status("Loading audio engine and workspace", .2f);
    try {
      window = std::make_unique<Window>(live);
      splash.status("Restoring workspace focus", .9f);
      if (!live && (JUCEApplication::getCommandLineParameters().contains("--workspace-check") || galleryMode)) {
        auto file = File::getCurrentWorkingDirectory().getChildFile("Verification/Splash.png");
        file.getParentDirectory().createDirectory();
        FileOutputStream out(file);
        out.setPosition(0);
        out.truncate();
        PNGImageFormat().writeImageToStream(splash.createComponentSnapshot(splash.getLocalBounds()),
                                            out);
      }
      window->frame->desk.grabKeyboardFocus();
      splash.status("Ready", 1);
      if (live) { splash.setVisible(false); }
    } catch (...) {
      splash.setVisible(false);
      AlertWindow::showAsync(
          MessageBoxOptions()
              .withTitle("KingKStudio")
              .withMessage("Startup failed. Check audio device and project folder permissions.")
              .withButton("Exit"),
          [this](int) { quit(); });
    }
  }
  struct Window : DocumentWindow, KeyListener, Timer {
    // Native child windows are drawn above JUCE siblings. Clip them to the
    // visible part of their own viewport, including occlusion by raised panes.
    std::map<HWND, String> regions;
    void timerCallback() override {
      auto &d = frame->desk;
      auto &stage = d.workspace;
      std::map<HWND, String> next;
      for (auto &ptr : d.editors) {
        auto &pane = *ptr;
        if (!pane.viewer.isShowing())
          continue;
        pane.followEditor();
        auto visit = [&](auto &self, Component &node) -> void {
          if (auto *native = dynamic_cast<HWNDComponent *>(&node)) {
            auto h = static_cast<HWND>(native->getHWND());
            RECT rect{};
            if (!h || !GetWindowRect(h, &rect) || rect.right <= rect.left || rect.bottom <= rect.top)
              return;
            auto pixels = [&](Component &c) {
              auto r = c.getScreenBounds();
              auto p = Desktop::getInstance().getDisplays().logicalToPhysical(r);
              return p.translated(-rect.left, -rect.top);
            };
            auto visible = pixels(pane.viewer).getIntersection(pixels(stage));
            if (pane.viewer.getVerticalScrollBar().isVisible())
              visible = visible.withRight(pixels(pane.viewer.getVerticalScrollBar()).getX());
            if (pane.viewer.getHorizontalScrollBar().isVisible())
              visible = visible.withBottom(pixels(pane.viewer.getHorizontalScrollBar()).getY());
            RectangleList<int> parts(visible);
            bool above = false;
            for (auto *child : stage.getChildren()) {
              if (above && child->isVisible())
                parts.subtract(pixels(*child));
              if (child == &pane)
                above = true;
            }
            String key = String::toHexString(int64(reinterpret_cast<intptr_t>(&node))) + "|";
            for (auto r : parts)
              key += r.toString() + ";";
            next[h] = key;
            if (regions[h] != key) {
              HRGN mask = CreateRectRgn(0, 0, 0, 0);
              for (auto r : parts) {
                auto piece = CreateRectRgn(r.getX(), r.getY(), r.getRight(), r.getBottom());
                CombineRgn(mask, mask, piece, RGN_OR);
                DeleteObject(piece);
              }
              if (!SetWindowRgn(h, mask, TRUE))
                DeleteObject(mask);
            }
            return;
          }
          for (auto *child : node.getChildren())
            self(self, *child);
        };
        visit(visit, pane.viewer);
      }
      regions.swap(next);
    }

    bool kiosk = false;
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    LONG_PTR style{};
    void screen() {
      auto hwnd = (HWND)getWindowHandle();
      if (!hwnd)
        return;
      if (!kiosk) {
        GetWindowPlacement(hwnd, &saved);
        style = GetWindowLongPtr(hwnd, GWL_STYLE);
        MONITORINFO monitor{sizeof(MONITORINFO)};
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor);
        auto b = monitor.rcMonitor;
        ShowWindow(hwnd, SW_RESTORE);
        SetWindowLongPtr(hwnd, GWL_STYLE,
                         style & ~LONG_PTR(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE | WS_MINIMIZE));
        SetWindowPos(hwnd, HWND_TOP, b.left, b.top, b.right - b.left, b.bottom - b.top,
                     SWP_FRAMECHANGED);
        kiosk = true;
      } else {
        SetWindowLongPtr(hwnd, GWL_STYLE, style & ~LONG_PTR(WS_MAXIMIZE | WS_MINIMIZE));
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        SetWindowPlacement(hwnd, &saved);
        kiosk = false;
      }
    }
    bool keyPressed(const KeyPress &k, Component *) override {
      if (k.isKeyCode(KeyPress::F11Key)) {
        screen();
        return true;
      }
      return false;
    }
    ~Window() override {
      stopTimer();
      removeKeyListener(this);
    }
    kks::Frame *frame;
    Window(bool live = true) : DocumentWindow("KingKStudio DAW v" JUCE_APPLICATION_VERSION_STRING, Suite::base, allButtons) {
      setUsingNativeTitleBar(true);
      setResizable(true, true);
      setResizeLimits(800, 450, 16384, 10000);
      setContentOwned(frame = new kks::Frame(live && !kks::suiteProbe), true);
      auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
      auto z = jmin(1.f, float(area.getWidth() - 30) / 1280, float(area.getHeight() - 62) / 748);
      centreWithSize(int(z * 1280), int(z * 748));
      addKeyListener(this);
      setVisible(true);
      setFullScreen(true);
      startTimerHz(30);
      frame->desk.grabKeyboardFocus();
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
  };
  struct DiscoveryTimer : Timer {
    std::function<void()> onTimer;
    void timerCallback() override { onTimer(); }
  } discovery;
  bool galleryMode=false;
  std::unique_ptr<Window> window;
  const String getApplicationName() override { return "KingKStudio Suite"; }
  const String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
  bool moreThanOneInstanceAllowed() override { return true; }
  void initialise(const String &args) override {
#include "../tests/PlaylistPass.h"
#include "../tests/RecordingPanel.h"
#include "../tests/DeviceFlow.h"
#include "CrownFlow.h"
    if(args=="--gallery"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      galleryMode=true;kks::suiteProbe=true;
      launch(false);
      Timer::callAfterDelay(900,[this]{
        auto& d=window->frame->desk;d.install(false,{});d.resetLayout();
        auto id=d.beat.pattern["id"].toString();auto period=d.song.period(id);
        for(int i=0;i<4;++i)for(int j=0;j<16;++j)if((i==0&&(j%4==0||j==11))||(i==1&&j%8==4)||(i==2&&j==12)||(i==3&&j%2==0))
          d.bank.addNote(d.beat.channels().getChild(i),60,j*.25,.20,100-(j%3)*8);
        for(int j=0;j<4;++j)d.song.clips.push_back({id,0,period*j,period,false});
        d.addFactory(0);for(int j=0;j<8;++j)for(int k:{0,3,7})d.bank.addNote(d.beat.active(),54+k+(j%4)*2,j*.5,.43,110-j*5);
        d.changed();d.roll.low=49;d.openView(2);d.refreshPage();snapshot("Workspace");
        d.guide=true;d.drawPage();snapshot("Recording");
        d.guide=false;d.expanded.addIfNotAlreadyThere("Factory Instruments");d.expanded.addIfNotAlreadyThere("Keys");
        d.expanded.addIfNotAlreadyThere("Plugin Library");d.expanded.addIfNotAlreadyThere("All instruments");
        d.tree();d.drawPage();snapshot("Library");
        d.makeCurve(-1,0);d.song.envelopes.back().points={{0,.42},{.2,.74},{.5,.56},{.75,.8},{1,.35}};
        d.first=0;d.windows[0].maximize();d.drawPage();snapshot("Playlist-Automation");
        d.windows[0].maximize();d.skin.theme(2);d.openView(3);d.windows[3].maximize();d.drawPage();snapshot("Piano-Roll");
        d.windows[3].maximize();d.skin.theme(4);d.openView(1);d.windows[1].maximize();d.drawPage();snapshot("Mixer");
        d.windows[1].maximize();d.skin.theme(0);d.openView(2);d.windows[2].maximize();d.drawPage();
        d.beat.row0=0;
        Timer::callAfterDelay(450,[this]{
          auto& desk=window->frame->desk;
          snapshot("Beat-Rack");
          auto& rack=desk.beat;
          Point<float> pos(20.f,74.f+33.f*rack.channels().getNumChildren());
          auto now=Time::getCurrentTime();
          MouseEvent press(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(ModifierKeys::leftButtonModifier),
             1,0,0,0,0,&rack,&rack,now,pos,now,1,false);
          rack.mouseDown(press);rack.mouseUp(press);
          Timer::callAfterDelay(550,[this]{
            snapshot("Add-Instrument");PopupMenu::dismissAllActiveMenus();
            Timer::callAfterDelay(300,[this]{
              auto& desk=window->frame->desk;
              desk.windows[2].maximize();desk.resetLayout();desk.drawPage();
              editors(0);
            });
          });
        });
      });return;
    }
    if(args=="--crown-instruments"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      kks::suiteProbe=true;int failures=0;String report;
      std::set<int> ids;
      for(auto name:{"CrownBass","CrownGuitar"}){
        auto fx=std::make_shared<kks::Slot>();fx->desc=kks::description(kks::standard(name));
        bool ok=fx->desc.isInstrument&&fx->desc.name==name&&ids.insert(fx->desc.uniqueId).second&&fx->load(48000);
        report<<name<<"  "<<fx->desc.name<<" id "<<fx->desc.uniqueId;
        if(ok){
          auto& plugin=*fx->plugin;
          std::unique_ptr<AudioProcessorEditor> ed(plugin.createEditorIfNeeded());ok=ed!=nullptr;
          for(double sr:{44100.,48000.,96000.}){
            plugin.prepareToPlay(sr,512);AudioBuffer<float> b(2,512);float peak=0;
            for(int i=0;i<32;i++){
              MidiBuffer midi;b.clear();
              if(i==0)midi.addEvent(MidiMessage::noteOn(1,36,uint8(100)),123);
              if(i==16)midi.addEvent(MidiMessage::noteOff(1,36),0);
              plugin.processBlock(b,midi);
              if(!i)ok&=b.getMagnitude(0,123)==0;
              peak=jmax(peak,b.getMagnitude(0,512));
            }
            report<<" "<<int(sr)<<" Hz "<<peak;
            ok&=peak>.00001f&&std::isfinite(peak);
          }
          auto sustained=[&](int technique){
            auto isolated=std::make_shared<kks::Slot>();isolated->desc=fx->desc;
            if(!isolated->load(48000))return -1.f;
            auto& voice=*isolated->plugin;
            AudioBuffer<float> b(2,512);float late=0,attack=0;
            for(int j=0;j<30;++j){
              MidiBuffer midi;b.clear();
              if(!j)midi.addEvent(MidiMessage::noteOn(1+technique,45,uint8(105)),0);
              voice.processBlock(b,midi);
              if(j<6)attack=jmax(attack,b.getMagnitude(0,512));
              if(j>=22)late=jmax(late,b.getMagnitude(0,512));
            }
            return attack>.0001f?late:-1.f;
          };
          float open=sustained(4),mute=sustained(1);
          report<<" open/mute "<<open<<"/"<<mute;
          ok&=fx->crownStrings()&&open>.0001f&&mute>=0&&mute<open*.15f;
          fx->save();ok&=fx->state.getSize()>0;
          if(auto* control=plugin.getHostedParameter(0)){
            kks::Rack rack,loaded;
            auto key=control->getParameterID();fx->midiBindings[273]=key;fx->trimDb=-3.f;
            rack.slots.push_back(fx);XmlElement root("Rack");rack.serialize(root);loaded.restore(root);
            bool recalled=loaded.slots.size()==1&&loaded.slots.front()->midiBindings[273]==key&&
              loaded.slots.front()->trimDb.load()==-3.f&&!key.isEmpty();
            report<<" controller+trim "<<int(recalled);ok&=recalled;
          }else ok=false;
          auto next=std::make_shared<kks::Slot>();next->desc=fx->desc;next->state=fx->state;ok&=next->load(48000);
        }
        report<<(ok?" PASS":" FAIL")<<"\n";if(!ok)failures++;
      }
      File::getCurrentWorkingDirectory().getChildFile("InstrumentChecks.txt").replaceWithText(report);
      setApplicationReturnValue(failures);quit();return;
    }
    if(args=="--crown-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      launch(false);
      Timer::callAfterDelay(1400,[this]{
        auto& u=window->frame->desk;
        auto dir=File::getCurrentWorkingDirectory();
        auto log=dir.getChildFile("CrownQA.txt");log.replaceWithText("");
        int failed=0;
        auto test=[&](bool b,String s){log.appendText(String(b?"PASS ":"FAIL ")+s+"\n");failed+=!b;};
        u.install(false,{});
        {
          auto library=dir.getChildFile("ShelfTest");library.createDirectory();
          XmlElement preset("CrownPreset");preset.setAttribute("plugin","Test");
          MemoryBlock data("test",4);preset.setAttribute("data",data.toBase64Encoding());
          preset.writeTo(library.getChildFile("Dry.kkstate"));
          auto pack=dir.getChildFile("Shelf.kkcollection");
          test(kks::Desk::CrownShelf::pack(library,"Test",pack)&&
               kks::Desk::CrownShelf::unpack(pack,"Other",dir)<0&&
               kks::Desk::CrownShelf::unpack(pack,"Test",dir.getChildFile("TestImport"))==1,"collection import and identity validation");
          kks::Slot meter;AudioBuffer<float> block(2,512);
          for(int c=0;c<2;++c)FloatVectorOperations::fill(block.getWritePointer(c),.5f,512);
          meter.trimDb=kks::Slot::matchDb(.0625f,.25f);
          meter.applyTrim(block,512);
          test(std::abs(block.getSample(0,511)-.25f)<.001f&&kks::Slot::matchDb(0,0)==0,"RMS comparison trim ramp and silence guard");
          u.engine.handleIncomingMidiMessage(nullptr,MidiMessage::controllerEvent(3,17,85));
          test(u.engine.ccChanged[273]&&u.engine.ccPending[273]==85,"controller channel and value capture");
          u.pollBindings();
          auto wav=dir.getChildFile("UserMap.wav");
          auto sample=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Strings").getChildFile("Guitar");
          auto cells=StringArray::fromTokens(StringArray::fromLines(sample.getChildFile("regions.txt").loadFileAsString())[0],"|","");
          if(cells.size()==6&&sample.getChildFile(cells[5]).copyFileTo(wav)){
            auto f=dir.getChildFile("Map.kkmap");f.replaceWithText("35|86|36|1|127|UserMap.wav");
            kks::Sound source;source.id=kks::patchCount-3;source.mapPath=f.getFullPathName();source.edges[0]=19;source.extra=2;source.position=4;source.drop=2;source.strum=9;source.fretSpan=4;source.velocityCurve=2;source.pickMode=3;source.preferred=3;source.attackStyle=2;source.pickup=7;
            XmlElement doc("Lane");source.save(doc);kks::Sound recalled;recalled.read(doc);
            test(recalled.custom&&recalled.custom->regions.size()==1&&recalled.edges[0]==19,"linked WAV map recall");
            test(recalled.extra==2&&recalled.position==4&&recalled.drop==2&&recalled.strum==9&&recalled.fretSpan==4&&recalled.velocityCurve==2&&recalled.pickMode==3&&recalled.preferred==3&&recalled.attackStyle==2&&recalled.pickup==7,"fretboard settings reload");
            f.replaceWithText("35|86|36|1|127|UserMap.wav|2|6|1\n35|86|36|1|127|UserMap.wav");
            kks::StringBank bank(false,f);kks::Strings neck(-3,&bank);
            neck.event(MidiMessage::noteOn(1,40,uint8(42)),16,1.);
            test(neck.voices[0].region&&neck.voices[0].region->articulation==2&&neck.voices[0].row==5&&neck.voices[0].art==4,"recorded technique bypasses modeled mute");
            neck.event(MidiMessage::noteOn(1,45,uint8(100)),16,1.);
            test(neck.voices[1].row==4&&neck.voices[1].region&&neck.voices[1].region->articulation==0,"chord string assignment and generic fallback");
            f.replaceWithText("30|55|36|1|127|UserMap.wav|0|0|0|3|2|0|2\n30|55|36|1|127|UserMap.wav|0|0|0|3|2|0|1\n30|55|36|1|127|UserMap.wav|0|0|0|3|2|1|1\n30|55|36|1|127|UserMap.wav|0|0|0|4|2|0|1\n30|55|36|1|127|UserMap.wav");
            kks::StringBank customBass(true,f);kks::Strings low(-4,&customBass);
            low.attackStyle=3;low.pickup=2;low.preferred=3;
            auto pluck=[&]{low.event(MidiMessage::noteOn(1,43,uint8(99)),16,1.);};
            pluck();auto& hit=low.voices[0];
            test(hit.region&&hit.region->take==1&&hit.region->style==3&&hit.row==2&&hit.tail,"recorded slap, preferred bass string and release match");
            float block[128];double shape[]={0,0,2,1400,85,240};
            low.render(block,64,48000,shape,0);
            low.event(MidiMessage::controllerEvent(1,64,127),16,1.);
            low.event(MidiMessage::noteOff(1,43),16,1.);
            test(hit.held&&!low.tails[0].region,"sustain defers release sample");
            low.event(MidiMessage::controllerEvent(1,64,0),16,1.);
            test(low.tails[0].region&&low.tails[0].region->release==1,"pedal up triggers mapped release");
            pluck();test(low.voices[1].region&&low.voices[1].region->take==2&&!low.voices[1].tail,"take rotation excludes mismatched releases");
            low.attackStyle=4;pluck();test(low.voices[2].region&&low.voices[2].region->style==4,"pop remains distinct");
            low.attackStyle=2;pluck();test(low.voices[3].finger,"untagged bass finger fallback");
          }else test(false,"map fixture");
          {
            kks::Sound source;source.id=kks::patchCount-3;source.extra=2;source.tuningMode=18;
            XmlElement doc("Lane");source.save(doc);kks::Sound recalled;recalled.read(doc);
            test(recalled.extra==2&&recalled.tuningMode==18&&recalled.openPitches()[7]==29,"eight-string Drop F preset reload");
            source.id=kks::patchCount-2;source.tuningMode=crown_tuning::custom;
            test(crown_tuning::parse("F0 C1 F1 Bb1 D2 G2",true,6,source.customPitches),"six-string custom bass validation");
            XmlElement bassDoc("Lane");source.save(bassDoc);recalled.read(bassDoc);
            test(recalled.stringCount()==6&&recalled.openPitches()==source.customPitches,"six-string custom bass reload");
            kks::Strings bass(-4);bass.configure(6,0,recalled.tuningMode,recalled.customPitches);
            test(bass.open(5)==17&&bass.stringFor(17)==5&&bass.stringFor(16)<0,"custom low bass fret mapping");
            test(!crown_tuning::keyswitch(bass.pitches(),6,17,true),"low bass note bypasses legacy keyswitch");
            kks::Strings guitar(-3);guitar.configure(6,0,18,{});
            test(guitar.open(5)==29&&guitar.stringFor(29)==5&&guitar.stringFor(28)<0,"Drop F guitar fret mapping");
          }
          kks::Strings pair(-5);pair.event(MidiMessage::noteOn(1,43,uint8(40)),16,1.);
          test(pair.voices[0].art==2&&pair.voices[1].art==2&&pair.voices[0].region!=pair.voices[1].region,"velocity + distinct L/R takes");
          pair.event(MidiMessage::controllerEvent(1,119,2),16,1.);pair.event(MidiMessage::noteOn(5,45,uint8(12)),16,1.);
          test(pair.voices[2].up&&pair.voices[2].art==4,"stroke plus explicit technique");
          auto phrase=File::getCurrentWorkingDirectory().getParentDirectory().getChildFile("MIDI/Bass - Fingerstyle 104 BPM.mid");
          MidiFile groove;auto input=phrase.createInputStream();int phrases=0;
          if(input&&groove.readFrom(*input)&&groove.getNumTracks()==1)
            for(auto* e:*groove.getTrack(0))if(e->message.isNoteOn()&&e->noteOffObject)++phrases;
          test(phrases==22&&groove.getTimeFormat()==480,"four-bar fingerstyle MIDI and paired releases");
          kks::Strings strict(-3);strict.fretSpan=3;strict.pickMode=3;
          auto hitString=[&](int note){strict.event(MidiMessage::noteOn(1,note,uint8(85)),16,1.);};
          hitString(41);hitString(42);hitString(88);
          test(strict.next==1,"physical mode rejects occupied string and excessive stretch");
          hitString(45);test(strict.voices[1].row==4,"open string exempt from spread");
          hitString(45);test(strict.voices[1].choked&&strict.voices[2].up,"retrigger damping and rapid economy alternate");
          strict.elapsed=.3;hitString(45);test(!strict.voices[3].up,"economy resets after half a beat at 120 bpm");
          strict.panic();hitString(88);test(strict.next==1&&strict.voices[0].row==0,"panic frees the neck");
          strict.panic();strict.velocityCurve=2;hitString(45);
          test(strict.voices[0].gain<.5,"hard velocity response");
          MidiMessageSequence seq;
          ValueTree hit("Note");hit.setProperty("pitch",45,nullptr);hit.setProperty("technique",2,nullptr);hit.setProperty("stroke",2,nullptr);
          kks::PatternEditor::emitPerformance(seq,4,hit,0);seq.addEvent(MidiMessage::noteOn(4,45,uint8(115)));
          MidiFile mid;mid.setTicksPerQuarterNote(960);mid.addTrack(seq);MemoryOutputStream output;mid.writeTo(output);
          MemoryInputStream stream(output.getData(),output.getDataSize(),false);MidiFile reload;strict.panic();
          if(reload.readFrom(stream)&&reload.getNumTracks())for(auto* note:*reload.getTrack(0))strict.event(note->message,16,1.);
          test(strict.voices[0].region&&strict.voices[0].up&&strict.voices[0].art==2&&strict.nextArt==-1,"MIDI file carries one-shot technique and direction before note");
        }
        for(int i=kks::patchCount-3;i<kks::patchCount;i++){
          auto pos=Point<float>(44.f,200.f+23.f*(i-kks::patchCount+3));
          MouseEvent click(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(ModifierKeys::leftButtonModifier),1,0,0,0,0,&u,&u,Time::getCurrentTime(),pos,Time::getCurrentTime(),2,false);
          u.mouseDown(click);
          auto& e=u.engine;int ix=e.midiTarget;
          test(u.instrumentWindow.isVisible()&&u.instrument.stringsMode==-kks::patches[i].program,"browser double click opens correct editor");
          if(ix<0)continue;
          u.instrument.tone.setSelectedId(i==kks::patchCount-2?5:4,sendNotificationSync);
          u.instrument.technique.setSelectedId(3,sendNotificationSync);
          test(u.song.lanes[ix].sound.technique==2&&u.song.lanes[ix].sound.tone!=0,"tone + articulation UI");
          test(u.musical('Z')==(i==kks::patchCount-2?36:48),"keyboard range");
          test(ix>=0&&e.armed<0&&!e.monitor,"routing "+String(kks::patches[i].name));
          int note=u.musical('Z');u.pressNote(note);
          AudioBuffer<float> block(2,256);float peak=0;
          for(int j=0;j<60;j++){
            e.audioDeviceIOCallbackWithContext(nullptr,0,block.getArrayOfWritePointers(),2,256,{});
            peak=jmax(peak,block.getMagnitude(0,256));
          }
          u.releaseNote(note);
          test(peak>.00001f&&std::isfinite(peak),"unarmed live peak "+String(peak,6));
          e.silenceKeys();
          e.handleIncomingMidiMessage(nullptr,MidiMessage::noteOn(1,note,uint8(108)));
          peak=0;
          for(int j=0;j<32;++j){
            e.audioDeviceIOCallbackWithContext(nullptr,0,block.getArrayOfWritePointers(),2,256,{});
            peak=jmax(peak,block.getMagnitude(0,256));
          }
          e.handleIncomingMidiMessage(nullptr,MidiMessage::noteOff(1,note));
          test(peak>.00001f,"MIDI input callback peak "+String(peak,5));
          u.bank.addNote(u.beat.active(),note,0,.75,44);
          test(u.roll.performance,"performance lanes enabled");
          auto& roll=u.roll;roll.groupEdit(50);roll.groupEdit(104);roll.groupEdit(122);
          test(int(u.beat.active().getChild(0)["technique"])==4,"override");
        }
        {
          const int bass=kks::patchCount-2;
          auto history=StringArray::fromLines(kks::root().getChildFile("RecentPlugins.txt").loadFileAsString());
          test(history.size()>=3&&history[0]==u.nativeKey(bass+1)&&history[1]==u.nativeKey(bass),"instrument history on disk in load order");
          auto original=u.expanded;auto saved=u.stars;
          u.stars.addIfNotAlreadyThere(u.nativeKey(bass));
          PluginDescription absent;absent.fileOrIdentifier=dir.getChildFile("Absent.vst3").getFullPathName();absent.name="Absent";absent.isInstrument=false;
          u.catalog.push_back(absent);
          u.expanded.add("Plugin Library");u.expanded.add("Starred plugins");u.expanded.add("Recently used");u.expanded.add("All effects");u.tree();
          int seen=0;bool flagged=false;
          for(auto& item:u.entries){
            if(item.group=="Native"&&item.factory==bass)++seen;
            if(item.group=="Missing"&&item.plugin==int(u.catalog.size())-1)flagged=true;
          }
          test(seen==2&&flagged,"library favorites, recent, and missing effect indicator");
          u.catalog.pop_back();u.expanded=original;u.stars=saved;u.tree();
        }
        u.song.clips.push_back({u.beat.pattern["id"].toString(),0,0,0,false});
        auto project=dir.getChildFile("Strings.kks");u.store(project);u.install(false,project);
        int count=0;for(auto c:u.beat.channels())for(auto n:c)if(int(n["technique"])==4&&int(n["stroke"])==2)count++;
        int styles=0;for(auto& l:u.song.lanes)if(l.sound.valid()&&l.sound.tone&&l.sound.technique==2)styles++;
        test(styles==3,"recall independent tones and techniques");
        test(count==3,"project techniques "+String(count));
        kks::Export job(u.song,dir.getChildFile("CrownRender"),true,48000,24,2.);
        job.startThread();job.waitForThreadToExit(-1);kks::Lane render;render.file=job.dir.getChildFile("00 Stereo mix.wav");
        test(u.lib.read(render)&&render.data->getMagnitude(0,render.data->getNumSamples())>.00001f,"stereo render");
        auto drums=File::getCurrentWorkingDirectory().getChildFile("Stage/VST3/KingKDrums.vst3");
        if(drums.exists()){
          auto dd=kks::description(drums);
          if(dd.isInstrument)u.insertFx(dd);
          u.syncRoll();
          auto& pr=u.roll;
          test(pr.drumMode&&!pr.performance&&pr.drumNames[38]=="Snare"&&pr.drumNames[40]=="Rimshot","hosted KKD note names");
          if(pr.drumMode){
            u.bank.addNote(u.beat.active(),38,.5,.25,89);
            pr.groupEdit(50);pr.groupEdit(340);
            auto hit=u.beat.active().getChild(0);
            test(int(hit["pitch"])==40&&int(hit["velocity"])==89&&double(hit["beat"])==.5,"mapped hit preserves velocity and beat");
            u.bank.undo.undo();test(int(hit["pitch"])==38,"drum articulation undo");
            u.bank.undo.redo();test(int(hit["pitch"])==40,"drum articulation redo");
          }
        }
        setApplicationReturnValue(failed);quit();
      });return;
    }
    if(args=="--rc3-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      launch(false);
      Timer::callAfterDelay(1300,[this]{
        auto& u=window->frame->desk;
        auto folder=File::getCurrentWorkingDirectory();
        auto log=folder.getChildFile("rc3-test.txt");log.replaceWithText("");
        auto check=[&](bool ok,String name){log.appendText((ok?String("OK "):String("FAIL "))+name+"\n");};
        u.install(false,{});u.syncRoll();
        check(u.nearestBuffer({128,192,256},512)==192&&u.nearestBuffer({64,128,512},512)==128,"buffer preference");
        u.clickVolume(35);check(std::abs(u.engine.clickLevel.load()-.35f)<.001f,"click level");u.song.click=true;
        check(u.availableStrip()==4,"first free");
        auto mouse=[](Component& c,int x,int y,int dx,int dy,bool middle){
          auto now=Time::getCurrentTime();return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(float(x),float(y)),
          ModifierKeys(middle?ModifierKeys::middleButtonModifier:ModifierKeys::leftButtonModifier),0,0,0,0,0,&c,&c,now,
          Point<float>(float(x-dx),float(y-dy)),now,1,dx||dy);
        };
        u.arrDown(mouse(u,u.x0+100,u.top+22,0,0,true));u.arrDrag(mouse(u,u.x0+60,u.top+22,-40,0,true));
        u.arrUp(mouse(u,u.x0+60,u.top+22,-40,0,true));check(u.origin>0&&!u.panList,"middle pan");u.origin=0;
        auto& r=u.roll;auto c=u.beat.active();u.bank.addNote(c,60,0,.25,110);
        auto id=u.beat.pattern["id"].toString();auto period=u.song.period(id);
        u.song.clips.push_back({id,0,0,0,false});
        u.grabAt=0;u.originalLength=period;u.resizeOrigin=u.origin=0;u.dragSpan=period;
        u.resizeInstance(u.song.clips[0],u.x1-u.x0,u.x1);
        check(u.song.clips[0].duration>period&&u.origin>0&&u.song.period(id)==period,"extend + edge");
        u.resizeInstance(u.song.clips[0],-(u.x1-u.x0)/2,u.x0);
        check(u.song.clips[0].duration<period,"shorten");
        u.song.clips[0].duration=period*2;u.dragSpan=0;
        u.song.clips.push_back({id,1,period,0,false});u.selectRange(0,1,0,2*period);u.arrangeCommand(701);u.placeTime=4*period;u.placeRow=3;u.arrangeCommand(703);
        check(u.song.clips.size()==4&&u.song.clips.back().track==4&&std::abs(u.song.clips.back().start-5*period)<.001,"clip clipboard");
        u.history(false);check(u.song.clips.size()==2,"undo");u.history(true);check(u.song.clips.size()==4,"redo");
        auto before=u.song.clips.size();u.erased=false;u.lastErase={u.x0,u.top+16};
        u.eraseLine({u.x1-1,u.top+16});check(u.song.clips.size()<before,"erase");u.history(false);
        check(u.song.clips.size()==before,"erase undo");
        u.syncRoll();
        r.low=56;r.setSize(820,450);r.cols=16;r.first=0;r.ranges();
        int ny=r.py(60)+4, edge=r.px(.25)-2;
        r.mouseDown(mouse(r,edge,ny,0,0,false));
        for(int i=0;i<20;++i)r.mouseDrag(mouse(r,r.left()+r.cols*r.width(),ny,r.left()+r.cols*r.width()-edge,0,false));
        r.mouseUp(mouse(r,edge,ny,0,0,false));
        check(r.first>0&&r.steps()>16,"note handle extended");
        edge=r.px(double(r.active().getChild(0)["length"]))-2;
        r.mouseDown(mouse(r,edge,ny,0,0,false));
        for(int i=0;i<25;++i)r.mouseDrag(mouse(r,r.left(),ny,r.left()-edge,0,false));
        r.mouseDrag(mouse(r,r.left()+r.width(),ny,r.left()+r.width()-edge,0,false));
        r.mouseUp(mouse(r,r.left()+r.width(),ny,0,0,false));
        check(double(r.active().getChild(0)["length"])==.25,"note handle shortened");
        r.pattern.setProperty("steps",16,nullptr);
        r.groupEdit(50);r.groupEdit(51);r.pasteBeat=1;r.groupEdit(52);check(r.active().getNumChildren()>=2,"note copy");
        u.beat.addChannel(u.song.lanes.empty()?File():File(u.beat.channels().getChild(0)["path"].toString()));
        check(u.beat.assignment(u.beat.active())==5&&u.availableStrip()==5,"sample assignment");
        auto vst=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory().getChildFile("VST3/KingKDrums.vst3");
        auto desc=kks::isolate(vst);if(desc.isInstrument)u.insertFx(desc);
        auto ch=u.beat.active();int source=u.number(ch["instrument"].toString())-1;
        check(source==5,"KKD assignment");
        if(source>=0){
          auto rack=u.song.lanes[source].rack;u.song.lanes[source].gain=-3;
          kks::Envelope a;a.rack=rack->id;u.song.envelopes.push_back(a);
          auto effect=std::make_shared<kks::Slot>();
          effect->desc=kks::isolate(vst.getSiblingFile("KingKVox.vst3"));
          if(effect->load(48000))rack->slots.push_back(effect);
          u.setAssignment(ch,8);check(rack->slots.size()==2&&u.song.lanes[7].rack->slots.back()==effect,"FX identity");
          check(u.song.lanes[7].rack==rack&&u.song.lanes[7].gain==-3&&u.song.envelopes.back().rack==rack->id&&u.availableStrip()==5,"dedicated rack migration");
          check(u.beat.assignment(ch)==8&&rack->slots.front()->plugin!=nullptr,"live instrument");
        }
        r.groupEdit(50);kks::PatternEditor::Recipe config;config.octaves=2;config.order=3;
        auto notes=r.active();if(!r.group.size()){u.bank.addNote(notes,60,0,1,100);r.groupEdit(50);}
        auto preview=r.generate(r.group,false,config,43);check(preview.size()==r.group.size(),"random preview");
        auto arp=r.generate(r.group,true,config,43);check(arp.size()>=2,"arp");
        u.addFactory(0);check(u.beat.assignment(u.beat.active())==6,"native lowest free");
        auto file=folder.getChildFile("Session.kks");u.store(file);u.install(false,file);
        check(u.song.clips.size()==4&&u.song.clips[0].duration==period*2,"session recall");
        check(u.song.lanes[7].rack->slots.size()==2&&u.song.lanes[7].rack->slots.front()->plugin!=nullptr,"hosted recall");
        check(u.recent.size()&&u.recent[0]==file.getFullPathName(),"recent");
        kks::Export ex(u.song,folder.getChildFile("Render"),true,48000,24,period*2);
        ex.startThread();ex.waitForThreadToExit(-1);
        kks::Lane result;result.file=ex.dir.getChildFile("00 Stereo mix.wav");
        check(u.lib.read(result)&&result.data->getMagnitude(0,result.data->getNumSamples())>.0001f&&result.data->getMagnitude(result.data->getNumSamples()/2,result.data->getNumSamples()/2)>.0001f,"WAV both cycles");
        for(int t=0;t<6;t++){u.skin.theme(t);u.setSize(t%2?1360:1920,t%2?768:1080);u.resetLayout();u.refreshPage();check(u.windows[1].getWidth()>u.windows[2].getWidth()&&u.windows[0].getWidth()>u.windows[2].getWidth(),"layout "+String(t));}
        quit();
      });return;
    }
    if(args=="--patch01-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      launch(false);
      Timer::callAfterDelay(1750,[this]{
        auto& u=window->frame->desk;u.syncRoll();auto& r=u.roll;
        auto log=File::getCurrentWorkingDirectory().getChildFile("patch-test.txt");log.replaceWithText("");
        auto check=[&](bool ok,String name){log.appendText((ok?String("OK "):String("FAIL "))+name+"\n");};
        auto vst=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory().getChildFile("VST3/KingKDrums.vst3");
        kks::Slot slot;slot.desc=kks::isolate(vst);
        check(slot.desc.name=="KingKDrums"&&uint32(slot.desc.uniqueId)==0xb7d2ca63u&&slot.load(48000),"bundled KKD instance");
        r.setSize(700,400);r.cols=16;r.first=0;r.low=48;r.pattern.setProperty("steps",16,nullptr);
        r.session.addNote(r.active(),52,0,4,100);r.focus=r.active().getChild(r.active().getNumChildren()-1);
        r.initial=0;r.drag=4;r.session.undo.beginNewTransaction();
        for(int i=0;i<280;++i)r.resizeEnd(r.left()+r.cols*r.width());
        check(r.steps()>256&&double(r.focus["length"])>64,"extend and scroll");
        r.session.undo.beginNewTransaction();
        for(int i=0;i<280;++i)r.resizeEnd(r.left());
        r.resizeEnd(r.left()+4*r.width());
        check(double(r.focus["length"])==1,"shorten");
        r.session.undo.undo();check(double(r.focus["length"])>64,"undo");
        r.session.undo.redo();check(double(r.focus["length"])==1,"redo");
        quit();
      });return;
    }
    if(args=="--workflow-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1" &&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      launch(false);
      Timer::callAfterDelay(1800,[this]{
        auto& u=window->frame->desk;
        auto log=File::getCurrentWorkingDirectory().getChildFile("Workflow.txt");log.replaceWithText("");
        auto check=[&](String name,bool ok){log.appendText(name+(ok?" OK\n":" FAIL\n"));};
        check("Keys",u.typing.getToggleState());
        auto& r=u.roll;
        u.syncRoll();r.setSize(640,420);r.pattern.setProperty("steps",128,nullptr);r.cols=16;r.ranges();
        r.horizontal.setCurrentRangeStart(24,sendNotificationSync);
        r.vertical.setCurrentRangeStart(10,sendNotificationSync);
        check("Scroll",r.first==24&&r.low==118-r.rows());
        r.follow(67.5);check("Follow",r.first==64);r.follow(0);check("Loop",r.first==0);
        for(auto n:{"808s","Bass","Claps","Cymbals","Drums","Hi-Hats","Instruments","Kicks","Loops","MIDI","Percussion","Presets","Snares","Sound FX","Vocals"}){
          auto f=kks::packRoot().getChildFile(n);u.expanded.add(f.getFullPathName());u.tree();
          bool ok=false;
          for(int j=1;j<int(u.entries.size());++j)if(u.entries[j-1].f==f){
            auto& e=u.entries[j];ok=e.depth==1&&(e.factory>=0||e.plugin>=0||e.f.existsAsFile());
          }
          check(n,ok);
        }
        bool removed=!u.prefs09.removed.isEmpty(),kars=false;
        for(auto e:u.entries)if(e.group=="Instrument"&&e.f.hasFileExtension("dll")&&e.f.existsAsFile()){
          kars=true;u.insertFx(u.catalog[e.plugin]);check("Target",u.beat.active()["instrument"].toString().isNotEmpty());break;
        }
        check("Index",removed?!kars:kars);
        u.managePlugins();auto& m=*u.manager;
        auto dir=File::getCurrentWorkingDirectory();m.prefs.add(dir);m.directory(dir.getFullPathName());m.remove.onClick();
        if(kars)for(int i=0;i<int(m.rows.size());++i)if(m.rows[i].desc.fileOrIdentifier.endsWithIgnoreCase("Kars-vst.dll")){
          auto file=File(m.rows[i].desc.fileOrIdentifier);m.table.selectRow(i);m.removePlugin.onClick();
          check("File retained",file.existsAsFile());break;
        }
        auto p=m.prefs;p.load();check("Preferences",!p.dirs.contains(dir.getFullPathName())&&!p.removed.isEmpty());
        quit();
      });return;
    }
    if(args=="--native-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      auto cwd=File::getCurrentWorkingDirectory();
      auto log=cwd.getChildFile("Native.txt");log.replaceWithText("");
      int failed=0;
      for(auto name:{"DPF-Plugins-v1.7/Kars-vst.dll","DPF-Plugins-v1.7/3BandEQ-vst.dll","dragonfly-reverb-3.2.10/DragonflyPlateReverb-vst.dll"}){
        auto f=cwd.getChildFile(name);kks::Slot slot;slot.desc=kks::isolate(f);
        if(slot.desc.pluginFormatName!="VST"||!slot.load(48000)){++failed;log.appendText("FAIL load "+String(name)+"\n");continue;}
        auto& p=*slot.plugin;
        bool synth=String(name).contains("Kars");
        AudioBuffer<float> b(jmax(2,p.getTotalNumInputChannels(),p.getTotalNumOutputChannels()),512);
        MidiBuffer midi;
        if(synth)midi.addEvent(MidiMessage::noteOn(1,60,uint8(108)),0);
        auto& params=p.getParameters();
        if(params.size())params[0]->setValueNotifyingHost(.71f);
        float before=params.size()?params[0]->getValue():0,peak=0,diff=0;
        for(int block=0;block<64;block++){
          b.clear();
          if(!synth&&block==0)for(int i=0;i<b.getNumChannels();++i)b.setSample(i,0,.35f);
          p.processBlock(b,midi);midi.clear();
          peak=jmax(peak,b.getMagnitude(0,512));
          if(!synth&&block==0)b.addSample(0,0,-.35f);
          diff=jmax(diff,b.getMagnitude(0,0,512));
        }
        bool editor=!p.hasEditor();
        if(p.hasEditor()){std::unique_ptr<AudioProcessorEditor> e(p.createEditorIfNeeded());editor=e&&e->getWidth()>0&&e->getHeight()>0;}
        slot.save();kks::Slot copy;copy.desc=slot.desc;copy.state=slot.state;
        bool state=copy.load(48000)&&params.size()&&copy.plugin->getParameters().size()&&std::abs(copy.plugin->getParameters()[0]->getValue()-before)<.005f;
        bool pass=slot.desc.isInstrument==synth&&peak>.00001f&&diff>.00001f&&std::isfinite(peak)&&state&&editor;
        if(!pass)++failed;
        log.appendText(String(pass?"PASS ":"FAIL ")+name+" peak "+String(peak,6)+" delta "+String(diff,6)+" state "+String(int(state))+" native editor "+String(int(p.hasEditor()&&editor))+" latency "+String(p.getLatencySamples())+"\n");
      }
      setApplicationReturnValue(failed);quit();return;
    }
    if (args == "--fit-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      auto path = SystemStats::getEnvironmentVariable("KKS_REVIEW_VST3", "");
      if (!File::isAbsolutePath(path) || !File(path).hasFileExtension("vst3;dll")) {
        setApplicationReturnValue(3);
        quit();
        return;
      }
      auto trace = File::getCurrentWorkingDirectory().getChildFile("Verification/FitStage.txt");
      trace.replaceWithText("Launch");
      launch(false);
      auto &desk = window->frame->desk;
      trace.appendText(" / Inspect VST3");
      shot = std::make_shared<kks::Slot>();
      shot->desc = kks::description(File(path));
      trace.appendText(" / Instantiate");
      if (shot->desc.name.isEmpty() || !shot->load(48000)) {
        setApplicationReturnValue(5);
        quit();
        return;
      }
      trace.appendText(" / Editor");
      desk.openEditor(shot);
      trace.appendText(" / Open");
      if (desk.editors.empty()) {
        setApplicationReturnValue(6);
        quit();
        return;
      }
      Timer::callAfterDelay(2200, [this] {
        measureFit("Open");
        auto &pane = *window->frame->desk.editors.back();
        pane.maximize();
        Timer::callAfterDelay(700, [this] {
          measureFit("Max");
          auto &pane = *window->frame->desk.editors.back();
          pane.maximize();
          pane.hide();
          window->frame->desk.openEditor(shot);
          Timer::callAfterDelay(1050, [this] {
            measureFit("Reopen");
            window->frame->desk.closeEditors();
            shot.reset();
            quit();
          });
        });
      });
      return;
    }
    if (args == "--editor-review" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      kks::suiteProbe = true;
      launch(false);
      auto &d = window->frame->desk;
      auto path = SystemStats::getEnvironmentVariable("KKS_REVIEW_VST3", "");
      if (File::isAbsolutePath(path) && File(path).hasFileExtension("vst3;dll")) {
        d.installEffect(-1, kks::description(File(path)));
        d.dirty = false;
        return;
      }
      d.installEffect(-1, kks::description(kks::standard("KingKVox")));
      d.installEffect(-1, kks::description(kks::standard("KingKGuitar")));
      d.dirty = false;
      return;
    }
    if (args == "--ui-review" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      launch(false);
      auto path = SystemStats::getEnvironmentVariable("KKS_CLIP_REVIEW", "");
      if (File::isAbsolutePath(path) && File(path).existsAsFile() &&
          File(path).hasFileExtension("wav")) {
        auto &d = window->frame->desk;
        d.setMode(false);
        d.addFile(File(path), false, 0);
        if (d.projectLoaded() && d.lane().data)
          d.showAudio(d.chosen);
        d.dirty = false;
      }
      return;
    }
    if(args=="--rc-views" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;
      launch(false);
      Timer::callAfterDelay(500,[this]{if(window)setApplicationReturnValue(rcViews());else setApplicationReturnValue(9);quit();});
      return;
    }
    if (args == "--workspace-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      launch(false);
      Timer::callAfterDelay(600, [this] {
        if (window) {
          setApplicationReturnValue(workspaceChecks());
          quit();
        }
      });
      return;
    }
    if (args.startsWith("--probe ")) {
      SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
      setApplicationReturnValue(
          kks::scanWorker(File(args.fromFirstOccurrenceOf("--probe ", false, false).unquoted())));
      quit();
      return;
    }
    if (args == "--suite-host" || args == "--suite-snapshot") {
      if (!File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", "")) ||
          SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") != "1") {
        setApplicationReturnValue(3);
        quit();
        return;
      }
      kks::suiteProbe = true;
      if (args == "--suite-host") {
        setApplicationReturnValue(kks::hostCheck());
        quit();
        return;
      }
      File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      window = std::make_unique<Window>();
      auto &d = window->frame->desk;
      d.install(false, {});
      d.guide = false;
      d.browser = false;
      editors(0);
      return;
    }
    if (args == "--host") {
      setApplicationReturnValue(kks::hostCheck());
      quit();
      return;
    }
    if (args.contains("--test") || args.contains("--devices")) {
      setApplicationReturnValue(kks::checks(args));
      quit();
      return;
    }
    launch(true);
    if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")!="1"){
      discovery.onTimer=[]{
        File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory()
            .getChildFile("CrownUpdates.exe").startAsProcess("--discover");
      };
      discovery.onTimer();
      discovery.startTimer(90000);
    }
  }
  std::shared_ptr<kks::Slot> shot;
  void measureFit(String phase) {
    auto &desk = window->frame->desk;
    if (desk.editors.empty()) {
      setApplicationReturnValue(8);
      return;
    }
    auto &p = *desk.editors.back();
    auto *ed = dynamic_cast<AudioProcessorEditor *>(p.viewer.getViewedComponent());
    if (!ed) {
      setApplicationReturnValue(9);
      return;
    }
    auto area = desk.workspace.getLocalBounds(), view = p.viewer.getLocalBounds(),
         actual = ed->getLocalBounds();
    bool scroll =
        p.viewer.getHorizontalScrollBar().isVisible() || p.viewer.getVerticalScrollBar().isVisible();
    bool ok =
        area.contains(p.getBounds()) &&
        (scroll ? (actual.getWidth() > area.getWidth() - 4 || actual.getHeight() > area.getHeight() - 31)
                : (view == actual && p.viewer.getViewPosition() == Point<int>()));
    auto file = File::getCurrentWorkingDirectory().getChildFile("Verification/EditorFit.txt");
    file.getParentDirectory().createDirectory();
    auto dims = [](auto b) { return String(b.getWidth()) + "x" + String(b.getHeight()); };
    file.appendText(String(ok ? "PASS " : "FAIL ") + p.effect->desc.name + " " + phase + " display " +
                    dims(Desktop::getInstance().getDisplays().getPrimaryDisplay()->totalArea) +
                    " workspace " + dims(area) + " editor " + dims(actual) + " view " + dims(view) +
                    " resize " + String(int(ed->isResizable())) + " scroll " + String(int(scroll)) +
                    " scale " + String(p.lastScale, 3) + "\n");
    if (!ok)
      setApplicationReturnValue(7);
  }
  void editors(int i) {
    if (i == (galleryMode?5:3)) {
      shot.reset();
      quit();
      return;
    }
    auto name = StringArray{"KingKVox", "KingKGuitar", "KingKDrums", "CrownGuitar", "CrownBass"}[i];
    auto desc = kks::description(kks::standard(name));
    if (kks::suiteProbe) {
      auto &d = window->frame->desk;
      if (i < 2) {
        kks::Lane t;
        t.name = i ? "Guitar" : "Vocals";
        d.song.lanes.push_back(t);
        d.selectLast();
      }
      d.insertFx(desc);
      if (!d.projectLoaded() || d.lane().rack->slots.empty()) {
        setApplicationReturnValue(2);
        quit();
        return;
      }
      shot = d.lane().rack->slots.front();
      d.drawPage();
      if(!galleryMode){d.message = "VST3    /    " + desc.name + "    /    v" + desc.version + "    /    Isolated suite";snapshot("Mixer-" + name);}
    } else {
      shot = std::make_shared<kks::Slot>();
      shot->desc = desc;
      shot->load(48000);
    }
    auto &host = window->frame->desk;
    host.openEditor(shot);
    if (host.editors.empty()) {
      setApplicationReturnValue(4);
      quit();
      return;
    }
    host.editors.back()->followEditor();
    Timer::callAfterDelay(1300, [this, i, name] {
      measureFit("Suite");
      auto hwnd = (HWND)window->getWindowHandle();
      RECT r{};
      GetClientRect(hwnd, &r);
      int w = r.right, h = r.bottom;
      auto dc = GetDC(hwnd);
      auto mem = CreateCompatibleDC(dc);
      auto bm = CreateCompatibleBitmap(dc, w, h);
      auto prev = SelectObject(mem, bm);
      if (PrintWindow(hwnd, mem, 3)) {
        SelectObject(mem, prev);
        BITMAPINFO info{};
        auto &b = info.bmiHeader;
        b.biSize = sizeof(b);
        b.biWidth = w;
        b.biHeight = -h;
        b.biPlanes = 1;
        b.biBitCount = 32;
        std::vector<uint32> pixels(size_t(w) * h);
        GetDIBits(mem, bm, 0, h, pixels.data(), &info, DIB_RGB_COLORS);
        Image im(Image::RGB, w, h, true);
        for (int y = 0; y < h; y++)
          for (int x = 0; x < w; x++)
            im.setPixelAt(x, y, Colour(pixels[y * w + x] | 0xff000000u));
        FileOutputStream stream(
            File::getCurrentWorkingDirectory().getChildFile("Verification/Hosted-" + name + ".png"));
        stream.setPosition(0);
        stream.truncate();
        PNGImageFormat().writeImageToStream(im, stream);
      } else
        SelectObject(mem, prev);
      DeleteObject(bm);
      DeleteDC(mem);
      ReleaseDC(hwnd, dc);
      window->frame->desk.closeEditors();
      editors(i + 1);
    });
  }
#include "../tests/WorkspaceChecks.h"
#include "../tests/RCViews.h"
  void snapshot(String name) {
    auto image = window->frame->createComponentSnapshot(window->frame->getLocalBounds());
    auto out =
        File::getCurrentWorkingDirectory().getChildFile("Verification").getChildFile(name + ".png");
    FileOutputStream stream(out);
    stream.setPosition(0);
    stream.truncate();
    PNGImageFormat().writeImageToStream(image, stream);
  }
  void systemRequestedQuit() override {
    if (!window) {
      quit();
      return;
    }
    auto &desk = window->frame->desk;
    if (desk.job) {
      desk.job->signalThreadShouldExit();
      return;
    }
    desk.halt();
    if (!desk.dirty) {
      quit();
      return;
    }
    AlertWindow::showAsync(
        MessageBoxOptions()
            .withTitle("Save your session?")
            .withMessage("Recorded WAV files stay in Takes even if you discard the arrangement.")
            .withButton("Save and stay")
            .withButton("Discard and quit")
            .withButton("Cancel")
            .withAssociatedComponent(window.get()),
        [this](int choice) {
          if (choice == 1 && window)
            window->frame->desk.store();
          if (choice == 2)
            quit();
        });
  }
  void shutdown() override { window.reset(); }
  void anotherInstanceStarted(const String &) override {
    if (window)
      window->toFront(true);
  }
};
START_JUCE_APPLICATION(StudioApp)


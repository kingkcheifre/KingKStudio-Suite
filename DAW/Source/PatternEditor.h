#pragma once
#include <JuceHeader.h>
#include "Session.h"
namespace kks {
#include "Highlight.h"
class PatternEditor : public juce::Component, private juce::ScrollBar::Listener, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget {
public:
  std::set<int> lit;
  std::function<void(ValueTree, int)> action;
  int playStep = -1;
  double playColumn=-1;
  Highlight highlight;
  bool autoFollow=true;
  static constexpr int maxSteps=1048576;
  int dragOrigin=0,extent=0;
  void growTo(double end){
    int needed=jmin(maxSteps,int(std::ceil(end*4.-1.e-7)));
    if(needed>steps())pattern.setProperty("steps",jmin(maxSteps,((needed+barSteps-1)/barSteps)*barSteps),&session.undo);
  }
  std::function<void(int)> rangeAction;
  double rulerBeat(int x){return jlimit(0.,steps()*.25,quant(.25*(first+(x-left())/double(width()))));}
  void saveHighlight(double a,double b){
    session.undo.beginNewTransaction("Piano roll range");
    pattern.setProperty("fromBeat",a,&session.undo);pattern.setProperty("toBeat",b,&session.undo);
    changed();repaint();
  }
  juce::ScrollBar horizontal{false},vertical{true};
  void scrollBarMoved(juce::ScrollBar* bar,double start)override{
    if(bar==&horizontal){first=roundToInt(start);ranges();}
    else low=jlimit(0,128-rows(),128-rows()-roundToInt(start));
    repaint();
  }
  bool performance=false,drumMode=false;
  std::array<String,128> drumNames{};
  int laneHeight()const{return performance?37:drumMode?19:0;}
  void drumChoices(PopupMenu& menu){
    for(int k=0;k<128;++k)if(drumNames[k].isNotEmpty())
      menu.addItem(300+k,drumNames[k]+"   /   "+String(k),true,focus.isValid()&&int(focus["pitch"])==k);
  }
  void performanceMenu(bool picking){
    PopupMenu m;int i=picking?120:100;
    auto names=picking?StringArray{"Follow instrument","Downstroke","Upstroke","Gallop","Chug","Scrape","Fret noise"}:StringArray{"Auto","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead","Soft","Tremolo","Slide in","Hammer-on","Pull-off","Vibrato","Harmonic","Downstroke","Upstroke","Gallop","Chug","Scrape","Fret noise"};
    if(drumMode)drumChoices(m);else for(auto name:names)m.addItem(i++,name);
    m.showMenuAsync(PopupMenu::Options(),[s=SafePointer<PatternEditor>(this)](int cmd){if(s&&cmd)s->groupEdit(cmd);});
  }
  void ranges(){
    if(!piano)return;
    first=jlimit(0,maxSteps-cols,first);
    int spare=jmax(cols,barSteps*2);
    extent=jmin(maxSteps,jmax(extent,jmax(steps()+spare,first+cols+spare)));
    low=jlimit(0,128-rows(),low);
    horizontal.setRangeLimits(0,extent,dontSendNotification);
    horizontal.setCurrentRange(first,cols,dontSendNotification);
    vertical.setRangeLimits(0,128,dontSendNotification);
    vertical.setCurrentRange(128-rows()-low,rows(),dontSendNotification);
  }
  void follow(double step){
    if(step==playColumn)return;
    playColumn=step;
    if(autoFollow&&drag==0&&!highlight.editing&&step>=0&&(step<first||step>=first+cols))
      first=jlimit(0,maxSteps-cols,int(step)/cols*cols);
    ranges();repaint();
  }
  std::function<int(ValueTree)> assignment;
  std::function<void(ValueTree, int)> adjust;
  juce::Rectangle<int> marquee;
  juce::Array<juce::ValueTree> group,clipboard;
  double pasteBeat=0;
#include "Creative.h"
  static void emitPerformance(juce::MidiMessageSequence& seq,int mc,ValueTree n,double t){
    int art=jlimit(0,19,int(n["technique"])),pick=jlimit(0,2,int(n["stroke"]));
    auto event=[&](MidiMessage m){m.setTimeStamp(t);seq.addEvent(m);};
    if(art||pick)event(MidiMessage::textMetaEvent(1,"KKS.Tech/"+String(mc)+"/"+String(int(n["pitch"]))+"/"+String(art)+"/"+String(pick)));
    event(MidiMessage::controllerEvent(mc,117,art));
    if(pick)event(MidiMessage::controllerEvent(mc,119,pick));
  }
  #include "Expression.h"
  void groupEdit(int cmd){
    if(cmd==59){legato();return;}
    if(cmd==60||cmd==61){expression(cmd==60);return;}
    if(cmd==57||cmd==58){creative(cmd==57,{},juce::Random::getSystemRandom().nextInt64());return;}
    session.undo.beginNewTransaction("Edit selected notes");
    auto dest=active();if(!dest.isValid())return;
    group.removeIf([&](auto& v){return v.getParent()!=dest;});
    if(drumMode&&cmd>=300&&cmd<428&&drumNames[cmd-300].isNotEmpty()){
      for(auto note:group)note.setProperty("pitch",cmd-300,&session.undo);
      low=jlimit(0,jmax(0,128-rows()),cmd-300-rows()/2);ranges();
    }
    if(cmd>=120&&cmd<=122)for(auto note:group)note.setProperty("stroke",cmd-120,&session.undo);
    if(cmd>=100&&cmd<=119)for(auto note:group)note.setProperty("technique",cmd-100,&session.undo);
    if(cmd==50) {group.clear();for(auto v:dest)group.add(v);}
    if(cmd==51||cmd==53){clipboard.clear();for(auto v:group)clipboard.add(v.createCopy());}
    if((cmd==52||cmd==53)&&clipboard.size()){
      double begin=steps()*.25,end=0;
      for(auto v:clipboard){begin=jmin(begin,double(v["beat"]));end=jmax(end,double(v["beat"])+double(v["length"]));}
      double delta=(cmd==53?end:pasteBeat)-begin;
      if(end+delta>262144.)return;
      if(end+delta>steps()*.25)pattern.setProperty("steps",int(std::ceil((end+delta)*4)),&session.undo);
      group.clear();
      for(auto v:clipboard){auto copy=v.createCopy();copy.setProperty("beat",double(v["beat"])+delta,nullptr);dest.addChild(copy,-1,&session.undo);group.add(copy);}
    }
    if(cmd==54||cmd==55)for(auto v:group)v.setProperty("pitch",jlimit(0,127,int(v["pitch"])+(cmd==54?1:-1)),&session.undo);
    if(cmd==56){for(auto v:group)dest.removeChild(v,&session.undo);group.clear();}
    changed();repaint();
  }
  int rowHeight=20, sounding=-1, chord=0, scale=0;
  double quantum=.25;
  std::function<void(int,bool)> listen;
  void audition(int key){
    if(key==sounding) return;
    if(sounding>=0 && listen) listen(sounding,false);
    sounding=key;
    if(key>=0 && listen) listen(key,true);
    repaint();
  }
  bool scaleTone(int n) const {
    return !scale || (scale==1?0xab5:0x5ad) & (1<<(n%12));
  }
  int tone(int n) const { n=jlimit(0,127,n);return scaleTone(n)?n:n-1; }
  double quant(double t)const{return snap?std::round(t/quantum)*quantum:t;}
  int low = 36, velocity = 100, first = 0, row0 = 0;
  double length = .25;
  Session &session;
  juce::ValueTree pattern;
  bool piano = false;
  int selected = 0;
  juce::TextButton add{"Add sample"}, mode{"Piano roll"}, place{"Place pattern"}, midi{"Export MIDI"};
  std::unique_ptr<juce::FileChooser> chooser;
  std::function<void()> changed;
  std::function<void(juce::ValueTree)> placed;
  juce::ValueTree channels() { return pattern.getChildWithName("Channels"); }
  juce::Rectangle<int> grid() const { return getLocalBounds().withTrimmedTop(48).reduced(8); }
  void toggle(juce::ValueTree channel, int pitch, int step) {
    session.undo.beginNewTransaction("Edit pattern");
    for (auto n : channel)
      if (n.hasType("Note") && int(n["pitch"]) == pitch &&
          std::abs(double(n["beat"]) - step * .25) < .001) {
        channel.removeChild(n, &session.undo);
        repaint();
        changed();
        return;
      }
    session.addNote(channel, pitch, step * .25, length, velocity);
    repaint();
    changed();
  }

public:
  PatternEditor(Session &s, std::function<void()> c, std::function<void(juce::ValueTree)> p)
      : session(s), changed(std::move(c)), placed(std::move(p)) {
    for (auto *b : {&add, &mode, &place, &midi})
      addAndMakeVisible(b);
    add.onClick = [this] {
      chooser = std::make_unique<juce::FileChooser>("Choose sample", packRoot(),
                                                    "*.wav;*.aiff;*.flac;*.ogg;*.mp3");
      chooser->launchAsync(
          juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
          [this](const juce::FileChooser &f) {
            if (!f.getResult().existsAsFile())
              return;
            addChannel(f.getResult());
          });
    };
    mode.onClick = [this] {
      if (refresh)
        refresh();
      piano = !piano;
      row0 = 0;
      mode.setButtonText(piano ? "Beat rack" : "Piano roll");
      repaint();
    };
    place.onClick = [this] {
      ensure();
      placed(pattern);
    };
    midi.onClick = [this] {
      ensure();
      chooser = std::make_unique<juce::FileChooser>("Export MIDI", juce::File{}, "*.mid");
      chooser->launchAsync(juce::FileBrowserComponent::saveMode |
                               juce::FileBrowserComponent::canSelectFiles |
                               juce::FileBrowserComponent::warnAboutOverwriting,
                           [this](const juce::FileChooser &f) {
                             if (f.getResult() == juce::File{})
                               return;
                             juce::MidiMessageSequence seq;
                             int index = 0;
                             for (auto ch : channels()) {
                               int mc = juce::jlimit(1, 16, ++index);
                               bool tagged=false;
                               for(auto note:ch)if(int(note["technique"])||int(note["stroke"])){tagged=true;break;}
                               for (auto n : ch) {
                                 double t = double(n["beat"]) * 960;
                                 if(tagged)emitPerformance(seq,mc,n,t);
                                 auto on = juce::MidiMessage::noteOn(mc, int(n["pitch"]),
                                                                     juce::uint8(int(n["velocity"])));
                                 on.setTimeStamp(t);
                                 seq.addEvent(on);
                                 auto off = juce::MidiMessage::noteOff(mc, int(n["pitch"]));
                                 off.setTimeStamp(t + double(n["length"]) * 960);
                                 seq.addEvent(off);
                               }
                             }
                             seq.updateMatchedPairs();
                             juce::MidiFile mf;
                             mf.setTicksPerQuarterNote(960);
                             mf.addTrack(seq);
                             auto target = f.getResult().withFileExtension("mid");
                             if (target.existsAsFile() && f.getResult() != target)
                               return;
                             TemporaryFile temp(target);
                             auto out = temp.getFile().createOutputStream();
                             if (out) {
                               out->setPosition(0);
                               out->truncate();
                               if (mf.writeTo(*out)) {
                                 out.reset();
                                 temp.overwriteTargetFileWithTemporary();
                               }
                             }
                           });
    };
  }
  void ensure() {
    auto list = session.root.getChildWithName("Patterns");
    if (pattern.getParent() != list) {
      pattern = list.getChild(0);
      if (!pattern.isValid())
        pattern = session.addPattern("Pattern 1");
      if (!channels().isValid())
        pattern.addChild(juce::ValueTree("Channels"), -1, nullptr);
      selected = 0;
    }
  }

  bool isInterestedInFileDrag(const StringArray &files) override {
    for (auto f : files)
      if (File(f).hasFileExtension("mid;midi"))
        return false;
    return isEnabled() && isShowing();
  }
  std::function<void()> addFromRow;
  std::function<void(ValueTree)> newSample;
  std::unique_ptr<MouseEvent> pendingClick;
  bool panning=false,dispatchClick=false;
  int initialRow=0,initialColumn=0;
  void addChannel(File f) {
    ensure();
    ValueTree ch("Channel");
    ch.setProperty("path", f.getFullPathName(), nullptr);
    ch.setProperty("name", f == File() ? "MIDI" : f.getFileNameWithoutExtension(), nullptr);
    channels().addChild(ch, -1, &session.undo);
    selected = channels().getNumChildren() - 1;
    if(f!=File()&&newSample)newSample(ch);
    changed();
    repaint();
  }
  void filesDropped(const StringArray &files, int, int) override {
    for (auto f : files)
      addChannel(File(f));
  }
  void choose(ValueTree pat) {
    pattern = pat;
    if (!channels().isValid())
      pattern.addChild(ValueTree("Channels"), -1, nullptr);
    extent=0;selected = row0 = first = 0;
    repaint();
  }

  int barSteps = 16;
  int rackWidth = 20;
  int cols = 16, drag = 0, anchor = 0, baseKey = 0;
  double initial = 0;
  ValueTree focus;
  bool snap = true;
  std::function<void(File)> preview;
  std::function<void()> refresh;
  std::function<void(ValueTree)> route;
  int steps() { return jlimit(1, 1048576, int(pattern["steps"])); }
  void resized() override {
    if(piano&&!horizontal.getParentComponent()){
      for(auto* b:{&horizontal,&vertical}){addAndMakeVisible(b);b->setAutoHide(false);b->setSingleStepSize(1);b->addListener(this);}
    }
    if(piano){
      vertical.setBounds(getWidth()-13,60,13,jmax(0,getHeight()-75));
      horizontal.setBounds(left(),getHeight()-13,jmax(0,getWidth()-left()-15),13);
      ranges();
    }
    auto r = getLocalBounds().removeFromTop(34);
    for (auto *b : {&add, &mode, &place, &midi})
      b->setBounds(r.removeFromLeft(109).reduced(2));
  }
  int left() { return piano ? 76 : 249; }
  int width() { return piano ? jmax(3, (getWidth() - left() - 16) / cols) : rackWidth; }
  int rows() { return jmax(1, piano ? jmin(128,(getHeight() - 151) / rowHeight) : (getHeight() - 60) / 33); }
  int px(double t) { return left() + int((t * 4 - first) * width()); }
  int py(int pitch) { return 60 + rowHeight * (low + rows() - 1 - pitch); }
  ValueTree active() { return channels().getChild(selected); }
  void paint(Graphics &g) override {
    if (!pattern.isValid())
      return;
    if(piano)ranges();
    if (!piano)
      cols = jlimit(1, 256, (getWidth() - left() - 6) / rackWidth);
    auto a = findColour(Slider::trackColourId);
    auto w = width();
    int end = 60 + rows() * (piano ? rowHeight : 33);
    auto label = [&](String s, int x, int y, int wid, int h, Colour c) {
      g.setColour(c);
      g.setFont(getLookAndFeel()
                    .getTextButtonFont(add, piano ? 16 : 25)
                    .withHeight(piano ? 13.f : 17.f)
                    .boldened());
      g.drawText(s, x, y, wid, h, Justification::centred);
    };
    label(pattern["name"].toString() + "    /    " + active()["name"].toString(), 440, 1,
          getWidth() - 444, 31, a);
    g.setColour(Colour(0x87101117));
    g.fillRect(0,36,getWidth(),getHeight()-36);
    if (piano)
      label(highlight.editing||double(pattern["toBeat"])>double(pattern["fromBeat"])?"":"KEYS", 0, 36, left(), 23, Colours::silver);
    else {
      label("M   S", 2, 36, 47, 23, Colours::silver);
      label("V    P", 50, 36, 54, 23, Colours::silver);
      label("FX", 107, 36, 32, 23, a);
      label("CHANNEL", 141, 36, 98, 23, Colours::silver);
    }
    for (int i = 0; i < cols; i++) {
      int x = left() + w * i;
      int pos=(first+i)%barSteps;
      if (!pos || (pos%4==0&&w>=12&&barSteps-pos>=4))
        label(String(1+(first+i)/barSteps)+(pos?"."+String(1+pos/4):String()),x,36,jmax(32,w*3),23,a);
    }
    if (!piano) {
      for (int j = 0; j < rows(); j++) {
        int k = j + row0, y = 60 + j * 33;
        auto ch = channels().getChild(k);
        if (!ch.isValid()) {
          if (k == channels().getNumChildren())
            label("+   Drop samples here", 8, y, 220, 30, Colours::silver);
          break;
        }
        auto c = ch.hasProperty("colour")
                     ? Colour(uint32(int(ch["colour"])))
                     : Colour::fromHSV(std::fmod(.42f + .139f * k, 1.f), .43f, .96f, 1.f);
        g.setColour(selected == k ? Colour(0xff383943) : Colour(0xff242530));
        g.fillRect(0, y, getWidth(), 32);
        if (selected == k) {
          g.setColour(a);
          g.fillRoundedRectangle(1, y + 3, 3, 26, 1);
          g.fillRoundedRectangle(left() - 7, y + 4, 4, 24, 1);
        }
        for (int b = 0; b < 2; b++) {
          g.setColour(bool(ch[b ? "solo" : "mute"]) ? (b ? a : Colours::salmon) : Colour(0xff545564));
          g.fillEllipse(7 + 21 * b, y + 9, 14, 14);
          float v = b ? (float(ch.getProperty("pan", 0.)) + 1) / 2
                      : float(ch.getProperty("volume", 1.)) / 1.5f;
          getLookAndFeel().drawRotarySlider(g, 50 + b * 26, y + 3, 26, 26, v, 3.9f, 8.66f, dummy);
        }
        g.setColour(c.darker(1.65f));
        g.fillRoundedRectangle(107, y + 3, 132, 26, 3);
        g.setColour(c);
        g.fillRect(107, y + 4, 3, 24);
        g.setColour(Colour(0xff15161e));
        g.fillRoundedRectangle(111, y + 4, 27, 24, 2);
        if (assignment)
          label(String(assignment(ch)), 109, y + 2, 28, 27, Colours::white);
        label((ch.hasProperty("layer") ? "+ " : "") + ch["name"].toString(), 139, y + 2, 98, 27, c);
        for (int i = 0; i < cols && first + i < 256; i++) {
          int x = left() + i * w;
          int vel = 0;
          for (auto n : ch)
            if (int(double(n["beat"]) * 4 + .001) == first + i)
              vel = int(n["velocity"]);
          auto tint = first + i >= steps() ? Colour((first + i) / 4 % 2 ? 0xff353038 : 0xff292b32)
                      : vel                ? c
                                           : Colour((first + i) / 4 % 2 ? 0xff635052 : 0xff444959);
          int pad = jmax(2, w - (i % 4 == 3 ? 5 : 2));
          g.setColour(Colour(0xff0b0c12));
          g.fillRoundedRectangle(x, y + 4, pad + 1, 25, 4);
          ColourGradient finish(tint.brighter(.28f),0,y+5,tint.darker(.55f),0,y+28,false);
          finish.addColour(.20,tint.brighter(.12f));finish.addColour(.57,tint);finish.addColour(.90,tint.darker(.38f));
          g.setGradientFill(finish);g.fillRoundedRectangle(x+1,y+5,pad,22,3);
          g.setColour(Colours::white.withAlpha(vel ? .58f : .22f));
          g.fillRect(x + 3, y + 6, jmax(1, w - 9), 1);
          if (playStep == first + i) {
            g.setColour(a);
            g.fillRect(x + 1, y + 28, w - 3, 2);
          }
          if (vel) {
            g.setColour(Colour(0xff232631));
            g.fillRect(x + 3, y + 21, jmax(1, (w - 9) * vel / 127), 3);
          }
        }
      }
      return;
    }
    low=jlimit(0,128-rows(),low);
    for (int j = 0; j < rows(); j++) {
      int key = low + rows() - 1 - j, y = 60 + j * rowHeight;
      bool black = MidiMessage::isMidiNoteBlack(key);
      g.setColour(!scaleTone(key)?Colour(0xff15161a):black ? Colour(0xff1e202b) : Colour(0xff292d39));
      g.fillRect(0, y, getWidth(), rowHeight-1);
      g.setColour(lit.count(key)||key==sounding ? Colours::orange
                  : black         ? Colour(0xff101117)
                  : key % 12 == 0 ? a
                                  : Colour(0xffc9ced8));
      g.fillRect(0, y, black ? 53 : 73, rowHeight-1);
      label(drumMode&&isPositiveAndBelow(key,128)&&drumNames[key].isNotEmpty()?drumNames[key]:MidiMessage::getMidiNoteName(key, true, true, 4), 4, y, black?46:66, rowHeight-1,
            black ? Colours::white : Colours::black);
    }
    label("Velocity", 0, end + 4, 74, 22, a);
    if(drumMode)label("Piece",0,getHeight()-34,74,18,a);
    if(performance){
      label("Technique",0,getHeight()-52,74,18,a);label("Picking",0,getHeight()-34,74,18,a);
    }
    for (int i = 0; i <= cols; i++) {
      g.setColour(Colour((first + i) % barSteps == 0 ? 0xff777580
                         : i % 4 == 0                ? 0xff4b5060
                                                     : 0xff181924));
      g.drawVerticalLine(left() + i * w, 60, getHeight());
    }
    for (int pass = 0; pass < 2; pass++)
      for (auto ch : channels())
        if ((ch == active()) == bool(pass))
          for (auto n : ch) {
            int x = px(n["beat"]), y = py(n["pitch"]), r = px(double(n["beat"]) + double(n["length"]));
            if (r <= left() || x >= getWidth())
              continue;
            Colour c = pass ? (focus == n || group.contains(n) ? a : Colour(0xff73d6bf)) : Colour(0xff565968);
            if (y >= 60 && y < end) {
              g.setColour(c);
              g.fillRoundedRectangle(jmax(x, left()) + 1, y + 1, jmax(2, r - jmax(x, left()) - 2), rowHeight-2,
                                     2);
              if(pass&&int(n["delta"])){
                Graphics::ScopedSaveState saved(g);g.reduceClipRegion(left(),60,getWidth()-left(),end-60);
                int dx=jmin(r,px(double(n["beat"])+double(n["span"])));
                int dy=py(int(n["pitch"])+int(n["delta"]))+rowHeight/2;
                g.setColour(Colours::gold);
                g.drawArrow(Line<float>(float(x),float(y+rowHeight/2),float(dx),float(dy)),1.6f,6,6);
                label(bool(n["slide"])?"S":"B",x,y,12,rowHeight,Colours::black);
              }
              else if(pass&&int(n["technique"])>0&&r-x>12){static const char* tags[]={"","T","M","L","O","A","X","S","TR","/","H","P","V","AH","D","U","G","C","SC","FN"};label(tags[jlimit(0,19,int(n["technique"]))],jmax(left(),x),y,18,14,Colours::black);}
              else if (pass && r - x > 38)
                label(MidiMessage::getMidiNoteName(n["pitch"], true, true, 4), jmax(left(), x), y, 38,
                      14, Colours::black);
            }
            if (pass && x >= left()) {
              if(performance){
                static const char* names[]={"Auto","Tight","Mid","Loose","Open","Hard","Dead","Soft","Trem","Slide","H-on","Pull","Vib","Harm","Down","Up","Gallop","Chug","Scrape","Fret"};
                int len=jlimit(14,55,r-x);
                label(names[jlimit(0,19,int(n["technique"]))],x,getHeight()-52,len,18,c);
                label(int(n["stroke"])==1?"D":int(n["stroke"])==2?"U":"-",x,getHeight()-34,len,18,c);
              }
              if(drumMode){
                int key=jlimit(0,127,int(n["pitch"]));
                label(drumNames[key].isEmpty()?String(key):drumNames[key],x,getHeight()-34,jlimit(16,68,r-x),18,c);
              }
              int h = int(n["velocity"]) * (68-laneHeight()) / 127;
              g.setColour(c);
              g.fillRect(x + 2, getHeight() - 15 - laneHeight() - h, 3, h);
              g.fillEllipse(x, getHeight() - 18 - laneHeight() - h, 7, 7);
            }
          }
    for(auto v:previewNotes){
      int x=px(v["beat"]),y=py(v["pitch"]);
      if(y>=60&&y<end){g.setColour(Colours::gold);g.drawRect(x,y,jmax(2,px(double(v["beat"])+double(v["length"]))-x),rowHeight-1,2);}
    }
    double start=highlight.editing?highlight.from:double(pattern["fromBeat"]);
    double stop=highlight.editing?highlight.to:double(pattern["toBeat"]);
    if(piano&&stop>start){
      int x=jmax(left(),px(start)),r=jmin(getWidth(),px(stop));
      if(r>x){g.setColour(a.withAlpha(.14f));g.fillRect(x,36,r-x,end-36);g.setColour(a);g.fillRect(x,36,r-x,3);}
      label(String(start,3)+" - "+String(stop,3),0,36,left(),23,a);
    }
    if(playColumn>=first&&playColumn<first+cols){
      float x=left()+float((playColumn-first)*w);
      g.setColour(Colours::black.withAlpha(.65f));g.drawLine(x+1,54,x+1,getHeight()-14,3);
      g.setColour(a);g.drawLine(x,54,x,getHeight()-14,2);
      Path head;head.addTriangle(x-5,48,x+5,48,x,57);g.fillPath(head);
    }
    if(drag==-2){g.setColour(a.withAlpha(.2f));g.fillRect(marquee);g.setColour(a);g.drawRect(marquee,1);}
  }
  Slider dummy;
  void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &m) override {
    int d = m.deltaY > 0 ? 1 : -1;
    if (!piano && e.x >= 106 && e.x < 139 && e.y >= 60 && adjust) {
      auto c = channels().getChild(row0 + (e.y - 60) / 33);
      if (c.isValid())
        adjust(c, d);
      return;
    }
    if (e.mods.isCtrlDown() && !piano)
      rackWidth = jlimit(13, 32, rackWidth + d);
    else if (piano && e.mods.isAltDown()){
      int y=jmax(0,e.y-60), k=low+rows()-1-y/rowHeight;
      rowHeight=jlimit(14,40,rowHeight+2*d);
      low=jlimit(0,128-rows(),k-rows()+1+y/rowHeight);
    } else if (e.mods.isCtrlDown()){
      int x=jmax(0,e.x-left());
      double at=first+double(x)/width();
      cols=jlimit(4,64,d>0?cols/2:cols*2);
      first=jlimit(0,maxSteps-cols,roundToInt(at-double(x)/width()));
    }
    else if (e.mods.isShiftDown())
      first = jlimit(0, jmax(0, (piano?maxSteps:steps()) - cols), first - 4 * d);
    else if (piano)
      low = jlimit(0, 128 - rows(), low + 3 * d);
    else
      row0 = jlimit(0, jmax(0, channels().getNumChildren() + 1 - rows()), row0 - d);
    ranges();repaint();
  }
  int paintFrom = 0;
  std::set<int> touched;
  bool brush(int s) {
    if (s < 0 || s >= 256 || (s >= steps() && drag == 7) || !touched.insert(s).second)
      return false;
    auto ch = active();
    if (!ch.isValid())
      return false;
    if (s >= steps())
      pattern.setProperty("steps", 4 * (1 + s / 4), &session.undo);
    bool found = false;
    for (int j = ch.getNumChildren(); --j >= 0;) {
      auto n = ch.getChild(j);
      if (n.hasType("Note") && int(double(n["beat"]) * 4 + .001) == s) {
        found = true;
        if (drag == 7)
          ch.removeChild(j, &session.undo);
      }
    }
    if (!found && drag == 6)
      session.addNote(ch, ch["path"].toString().isEmpty() ? 36 : 60, s * .25, length, velocity);
    return found == (drag == 7);
  }
  void resizeEnd(int x){
    const int edge=left()+cols*width();
    if(x>=edge-6) first=jmin(1048576-cols,first+1);
    else if(x<=left()+6)first=jmax(0,first-1);
    double end=(first+jlimit(0.,double(cols),(x-left())/double(width())))*.25;
    length=jmax(.0625,quant(end-initial));
    int needed=int(std::ceil((initial+length)*4));
    if(needed>steps())pattern.setProperty("steps",needed,&session.undo);
    focus.setProperty("length",length,&session.undo);
    ranges();repaint();
  }
  void mouseUp(const MouseEvent &e) override {
    if(highlight.editing){highlight.editing=false;saveHighlight(highlight.from,highlight.to);return;}
    if(pendingClick){
      auto down=std::move(pendingClick);
      if(!panning&&e.getDistanceFromDragStart()<4){dispatchClick=true;mouseDown(*down);dispatchClick=false;}
      panning=false;
    }
    if(drag==3||drag==4){beginDragAutoRepeat(0);if(focus.isValid()&&!group.contains(focus)){group.clear();group.add(focus);}}
    audition(-1);
    if (drag >= 6)
      session.undo.beginNewTransaction();
    drag = 0;
    touched.clear();repaint();
  }
  void mouseDown(const MouseEvent &e) override {
    audition(-1);
    drag = 0;
    ensure();
    int x = e.x, y = e.y;
    if(piano&&y>=36&&y<60&&x>=left()){
      if(e.mods.isPopupMenu()){
        if(double(pattern["toBeat"])>double(pattern["fromBeat"]))Highlight::menu(this,[s=SafePointer<PatternEditor>(this)](int cmd){
          if(s&&cmd&&s->rangeAction)s->rangeAction(cmd);
        });
      }else if(e.mods.isLeftButtonDown())highlight.begin(rulerBeat(x),pattern["fromBeat"],pattern["toBeat"],1.5/width());
      return;
    }
    if (y < 60)
      return;
    if(e.mods.isMiddleButtonDown()&&!dispatchClick){pendingClick=std::make_unique<MouseEvent>(e);initialRow=piano?low:row0;initialColumn=first;return;}
    int step = first + (x - left()) / width();
    session.undo.beginNewTransaction();
    if (!piano) {
      int k = row0 + (y - 60) / 33;
      if (k == channels().getNumChildren() && k < row0 + rows() && e.mods.isLeftButtonDown() && addFromRow) {
        addFromRow();
        return;
      }
      auto ch = channels().getChild(k);
      if (!ch.isValid())
        return;
      selected = k;
      if (refresh)
        refresh();
      if (action && x < left() && x >= 106) {
        action(ch, e.mods.isMiddleButtonDown()  ? 1
                   : e.mods.isRightButtonDown() ? 1
                   : x < 139                    ? (e.getNumberOfClicks() > 1 ? 4
                                                   : e.mods.isShiftDown()    ? 6
                                                                             : 11)
                   : e.getNumberOfClicks() > 1  ? 5
                                                : 0);
        return;
      }
      if (x < 50) {
        auto id = x < 26 ? "mute" : "solo";
        ch.setProperty(id, !bool(ch[id]), &session.undo);
      } else if (x < 106) {
        drag = x < 78 ? 1 : 2;
        initial = ch.getProperty(drag == 1 ? "volume" : "pan", drag == 1 ? 1. : 0.);
      } else if (x < left()) {
        if (x < 139 && route) {
          route(ch);
          return;
        }
        if (e.getNumberOfClicks() > 1) {
          mode.triggerClick();
          return;
        }
        auto file = ch["path"].toString();
        if (preview && File::isAbsolutePath(file))
          preview(File(file));
      } else if (step < 256 && step < first + cols) {
        drag = e.mods.isRightButtonDown() ? 7 : 6;
        touched.clear();
        paintFrom = step;
        brush(step);
      }
    } else {
      if(e.mods.isCtrlDown()&&e.mods.isLeftButtonDown()&&x>=left()){
        drag=-2;marquee={};group.clear();focus={};return;
      }
      if (e.mods.isMiddleButtonDown()) {
        pasteBeat=jlimit(0.,maxSteps*.25-length,quant(.25*(first+jmax(0,x-left())/double(width()))));
        PopupMenu m,selection;
        int cmd=50;
        for(auto name:StringArray{"Select all","Copy","Paste here","Duplicate","Up one semitone","Down one semitone","Delete selected","Arpeggiator...","Randomize...","Legato  Ctrl+L","Slide notes...","Pitch bend..."}){
          selection.addItem(cmd,name,cmd==50||(cmd==52?!clipboard.isEmpty():!group.isEmpty()));++cmd;
        }
        if(drumMode&&!group.isEmpty()){
          PopupMenu kit;drumChoices(kit);m.addSubMenu("KingKDrums / selected hits",kit);
        }
        if(performance&&!group.isEmpty()){
          PopupMenu techniques;int index=100;
          for(auto text:StringArray{"Auto / velocity","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead","Soft pick","Tremolo","Slide in","Hammer-on","Pull-off","Vibrato","Harmonic","Downstroke","Upstroke","Gallop","Chug","Scrape","Fret noise"})techniques.addItem(index++,text);
          m.addSubMenu("Crown Strings / selected notes",techniques);
        }
        m.addSubMenu("Selection  /  Ctrl-drag",selection);
        m.addItem(1, "Snap to grid", true, snap);
        m.addItem(2,"Follow playback",true,autoFollow);
        m.addItem(2, "Beat Rack");
        PopupMenu stamps, keys, grid;
        int i=0;
        for(auto name:StringArray{"Single","Major","Minor","Dominant 7","Major 7","Minor 7","Major 9","Minor 9"}){
          stamps.addItem(10+i,name,true,chord==i);++i;
        }
        keys.addItem(20,"Chromatic",true,!scale);
        keys.addItem(21,"C major",true,scale==1);
        keys.addItem(22,"C minor",true,scale==2);
        for(int j=0;j<5;++j)grid.addItem(30+j,"1/"+String(4<<j),true,snap&&quantum==1./(1<<j));
        m.addSubMenu("Stamp",stamps);m.addSubMenu("Scale lock",keys);m.addSubMenu("Grid",grid);
        m.addItem(40,"Quantize channel");m.addItem(41,"Transpose +1");m.addItem(42,"Transpose -1");
        m.addItem(43,"Humanize velocity");m.addItem(44,"Strum chords");
        m.showMenuAsync(PopupMenu::Options().withParentComponent(this),
                        [s = SafePointer<PatternEditor>(this)](int n) {
                          if(!s||!n)return;
                          if(n==2){s->autoFollow=!s->autoFollow;return;}
                          if(n>=10&&n<20)s->chord=n-10;
                          if(n>=20&&n<30)s->scale=n-20;
                          if(n>=30&&n<35){s->quantum=1./(1<<(n-30));s->snap=true;}
                          if(n>=50){s->groupEdit(n);return;}
                          if(n>=40){
                            auto& u=s->session.undo;u.beginNewTransaction("Piano roll");
                            auto c=s->active().createCopy();
                            int index=0;
                            for(auto v:s->active()){
                              double t=v["beat"];int k=v["pitch"];
                              if(n==40)v.setProperty("beat",jmin(s->steps()*.25-s->quantum,std::round(t/s->quantum)*s->quantum),&u);
                              if(n==41||n==42)v.setProperty("pitch",jlimit(0,127,k+(n==41?1:-1)),&u);
                              if(n==43)v.setProperty("velocity",jlimit(1,127,int(v["velocity"])+((index++*13+k*7)%15)-7),&u);
                              if(n==44){int count=0;for(auto a:c)if(std::abs(double(a["beat"])-t)<.001&&int(a["pitch"])<k)++count;
                                v.setProperty("beat",jmin(s->steps()*.25-.001,t+count*.025),&u);}
                            }s->changed();
                          }
                          s->repaint();
                          if (s && n == 1)
                            s->snap = !s->snap;
                          if (s && n == 2)
                            s->mode.triggerClick();
                        });
        return;
      }
      if(!active().isValid())return;
      int key = low + rows() - 1 - (y - 60) / rowHeight;
      if(x<left()){
        if(key>=low && !e.mods.isRightButtonDown()){drag=-1;audition(jlimit(0,127,key));}
        return;
      }

      bool vel = key < low;
      focus = {};
      for (auto n : active())
        if ((vel || int(n["pitch"]) == key) && x >= px(n["beat"]) &&
            x <= px(double(n["beat"]) + double(n["length"])) + (vel?0:2)) {
          focus = n;
          break;
        }
      pasteBeat=jmax(0.,quant(.25*(first+(x-left())/double(width()))));
      if(!focus.isValid()&&!vel&&e.mods.isLeftButtonDown()&&!dispatchClick){pendingClick=std::make_unique<MouseEvent>(e);group.clear();return;}
      if(!focus.isValid()&&step>=maxSteps)return;
      if(!group.contains(focus)){group.clear();if(focus.isValid())group.add(focus);}
      if((performance||drumMode)&&vel&&y>=getHeight()-15-laneHeight()){
        if(focus.isValid())performanceMenu(y>=getHeight()-34);
        return;
      }
      if (focus.isValid() && e.mods.isRightButtonDown()) {
        active().removeChild(focus, &session.undo);
        focus = {};
      } else if (e.mods.isRightButtonDown())
        return;
      else if (vel) {
        drag = 5;
        mouseDrag(e);
      } else if (!focus.isValid()) {
        key=tone(key);
        auto at=jlimit(0.,maxSteps*.25-length,quant((first+(x-left())/double(width()))*.25));
        growTo(at+length);
        static constexpr int stamps[][4]={{},{4,7},{3,7},{4,7,10},{4,7,11},{3,7,10},{4,7,11,14},{3,7,10,14}};
        for(int delta:stamps[chord])if(delta && key+delta<128)
          session.addNote(active(),key+delta,at,length,velocity);
        session.addNote(active(), key, at, length, velocity);
        focus = active().getChild(active().getNumChildren() - 1);
        drag = 4;
      } else
        drag = x >= jmin(left()+cols*width(),px(double(focus["beat"])+double(focus["length"]))) - 7 ? 4 : 3;
      if (focus.isValid()) {
        dragOrigin=first;
        if((drag==3||drag==4)&&!dispatchClick)beginDragAutoRepeat(55);
        initial = focus["beat"];
        baseKey = focus["pitch"];
        if(!vel)audition(baseKey);
      }
    }
    changed();
    repaint();
  }
  void mouseDrag(const MouseEvent &e) override {
    if(highlight.editing){highlight.move(rulerBeat(e.x));repaint();return;}
    if(pendingClick){
      if(!panning&&e.getDistanceFromDragStart()<4)return;
      panning=true;
      if(pendingClick->mods.isMiddleButtonDown()){
        first=jlimit(0,jmax(0,(piano?maxSteps:256)-cols),initialColumn-e.getDistanceFromDragStartX()/width());
        if(piano){low=jlimit(0,128-rows(),initialRow+e.getDistanceFromDragStartY()/rowHeight);ranges();}
        else row0=jlimit(0,jmax(0,channels().getNumChildren()+1-rows()),initialRow-e.getDistanceFromDragStartY()/33);
        repaint();return;
      }
      drag=-2;
    }
    if(drag==-2){marquee=Rectangle<int>(e.getMouseDownPosition(),e.getPosition());group.clear();for(auto v:active())if(marquee.intersects(Rectangle<int>(px(v["beat"]),py(v["pitch"]),jmax(1,px(double(v["beat"])+double(v["length"]))-px(v["beat"])),rowHeight)))group.add(v);repaint();return;}
    if(drag==-1){audition(jlimit(0,127,low+rows()-1-jmax(0,e.y-60)/rowHeight));return;}
    if (drag >= 6) {
      int target =
          jlimit(first, jmax(first, jmin(first + cols, 256) - 1), first + (e.x - left()) / width());
      bool update = false;
      while (paintFrom != target) {
        paintFrom += target > paintFrom ? 1 : -1;
        update |= brush(paintFrom);
      }
      if (update) {
        repaint();
        changed();
      }
      return;
    }
    if (drag == 1 || drag == 2)
      active().setProperty(drag == 1 ? "volume" : "pan",
                           jlimit(drag == 1 ? 0. : -1., drag == 1 ? 1.5 : 1.,
                                  initial - e.getDistanceFromDragStartY() * .01),
                           &session.undo);
    else if (focus.isValid() && drag >= 3) {
      if(drag==3){
        if(e.x>=left()+cols*width()-10)first=jmin(maxSteps-cols,first+1);
        if(e.x<=left()+10)first=jmax(0,first-1);
        ranges();
      }
      auto q = [&](double t) { return quant(t+(first-dragOrigin)*.25); };
      if(drag==3&&group.size()>1&&group.contains(focus)){
        double dt=q(initial+e.getDistanceFromDragStartX()/(4.*width()))-double(focus["beat"]);
        int dp=baseKey-e.getDistanceFromDragStartY()/rowHeight-int(focus["pitch"]);
        for(auto v:group){dt=jlimit(-double(v["beat"]),maxSteps*.25-double(v["length"])-double(v["beat"]),dt);dp=jlimit(-int(v["pitch"]),127-int(v["pitch"]),dp);}
        for(auto v:group){v.setProperty("beat",double(v["beat"])+dt,&session.undo);v.setProperty("pitch",int(v["pitch"])+dp,&session.undo);}
      }else if (drag == 3) {
        focus.setProperty("beat",
                          jlimit(0., maxSteps*.25-double(focus["length"]),
                                 q(initial + e.getDistanceFromDragStartX() / (4. * width()))),
                          &session.undo);
        focus.setProperty("pitch", tone(baseKey - e.getDistanceFromDragStartY() / rowHeight),
                          &session.undo);
      }
      if(drag==3){
        growTo(double(focus["beat"])+double(focus["length"]));
        for(auto v:group)growTo(double(v["beat"])+double(v["length"]));
        audition(int(focus["pitch"]));
      }
      if(drag==4)resizeEnd(e.x);
      if (drag == 5)
        focus.setProperty("velocity", jlimit(1, 127, (getHeight() - 15 - laneHeight() - e.y) * 127 / (68-laneHeight())), &session.undo);
    } else
      return;
    changed();
    repaint();
  }
};
} // namespace kks

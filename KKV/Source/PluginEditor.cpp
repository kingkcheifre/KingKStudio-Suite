#include "PluginEditor.h"
#include <BinaryData.h>
#include "Suite.h"
using namespace Vox;
namespace {
const Colour white(0xfff3f2fa),muted(0xffb8b7c6),base(0xff101015),well(0xff0b0c11),steel(0xff34343f);
struct Skin:Suite::Style {
 void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float v,float,float,Slider::SliderStyle,Slider&)override{
  float cx=x+w*.5f;g.setColour(well);g.fillRoundedRectangle(cx-4,y,8,h,4);
  g.setColour(accent);g.fillRect(cx-1,v,2.f,jmax(0.f,y+h-v));
  for(int i=0;i<27;i++){g.setColour(muted.darker());g.fillRect(cx-21,y+h*i/26.f,i%3?7.f:12.f,1.f);}
  ColourGradient cap(white,cx,v-18,steel,cx,v+18,false);cap.addColour(.22,Colour(0xff737380));cap.addColour(.7,Colour(0xffc2c3ce));
  g.setGradientFill(cap);g.fillRoundedRectangle(cx-16,v-18,32,36,3);
  g.setColour(well);g.fillRect(cx-16,v-3,32.f,6.f);g.setColour(accent);g.fillRect(cx-16,v-1,32.f,2.f);
 }
};
using Rect=Rectangle<int>;
using AP=AudioProcessorValueTreeState;
const char* groups[]={
 "pitchStrength pitchSpeed human","gate gateRatio gateAttack gateRelease","lowcut highcut","freq1 gain1 q1 freq2 gain2 q2 freq3 gain3 q3",
 "comp ratio attack release knee makeup parallel","sFreq sThresh sDepth sRelease","drive bias tone colourMix",
 "double offset spread harmony","chorus rate depth width","delay time feedback damping bpm","verb room dark stereo","boost ceiling limitRelease"};
const char* captions[]={
 "Strength|Speed|Humanize","Threshold|Ratio|Attack|Release","High pass|Low pass","Low Hz|Gain|Q|Mid Hz|Gain|Q|High Hz|Gain|Q",
 "Threshold|Ratio|Attack|Release|Knee|Makeup|Blend","Frequency|Threshold|Max cut|Release","Drive|Bias|Tone|Mix",
 "Blend|Offset|Spread|Harmony","Mix|Rate|Depth|Width","Mix|Time|Feedback|Damping|Tempo","Mix|Size|Damping|Width","Push|Ceiling|Release"};
String units(String id){
 auto matches=[&](String s){return StringArray::fromTokens(s," ","").contains(id);};
 if(matches("comp gate knee input output makeup boost sDepth sThresh ceiling")||id.startsWith("gain"))return " dB";
 if(matches("gateAttack gateRelease attack release offset pitchSpeed time sRelease depth limitRelease"))return " ms";
 if(matches("lowcut highcut sFreq rate")||id.startsWith("freq"))return " Hz";
 if(id=="bpm")return " bpm";if(id=="harmony")return " st";if(id=="spread")return " ct";
 if(id.startsWith("q")||matches("ratio gateRatio"))return "";
 return " %";
}
String noteName(float f){
 if(f<=0)return "--";int n=roundToInt(69+12*std::log2(f/440));return String(notes[(n+120)%12])+String(n/12-1);
}
}
struct KingKVoxAudioProcessorEditor::Panel final:Component,Timer{
 Processor& p;Skin skin;
 Image mic=ImageCache::getFromMemory(BinaryData::mic_png,BinaryData::mic_pngSize);
 Image grain{Image::RGB,160,120,true};
 OwnedArray<Component> items;
 std::vector<std::unique_ptr<AP::SliderAttachment>> sliders;
 std::vector<std::unique_ptr<AP::ButtonAttachment>> buttons;
 std::vector<std::unique_ptr<AP::ComboBoxAttachment>> boxes;
 std::vector<ValueTree> undo,redo;
 ValueTree compare;
 StringArray labels;Array<Rect> caption;
 TooltipWindow tips{this,650};
 ComboBox *presets=nullptr,*themes=nullptr;
 File chosen;Array<File> users;std::unique_ptr<FileChooser> chooser;
 TextButton *ab=nullptr,*on=nullptr;
 int active=Pitch,theme=3,monitor=0,drag=-1,hover=-1,edit=-1,lastRevision=-1;
 bool alternate=false,dragging=false;
 float meters[5]{},peak[2]{};
 String status;
 dsp::FFT fft{11};std::array<float,4096> spectrum{};
 Panel(Processor& processor):p(processor){
  theme=Suite::read("KingKVox",3);
  skin.theme(theme);setLookAndFeel(&skin);
  Random rnd(325);
  for(int y=0;y<120;y++){int k=rnd.nextInt(9);for(int x=0;x<160;x++){
   auto v=uint8(31+k+rnd.nextInt(5));grain.setPixelAt(x,y,Colour(v,v,uint8(v+6)));
  }}
  compare=p.snapshot();refresh();startTimerHz(30);
 }
 ~Panel()override{stopTimer();clear();setLookAndFeel(nullptr);}
 void clear(){sliders.clear();buttons.clear();boxes.clear();items.clear();labels.clear();caption.clear();}
 void later(){MessageManager::callAsync([self=SafePointer<Panel>(this)]{if(self)self->refresh();});}
 template<class T>T* put(T* c,Rect r){items.add(c);addAndMakeVisible(c);c->setBounds(r);return c;}
 void checkpoint(){if(undo.size()>=48)undo.erase(undo.begin());undo.push_back(p.snapshot());redo.clear();}
 void history(bool back){
  auto& from=back?undo:redo;auto& to=back?redo:undo;if(from.empty())return;
  to.push_back(p.snapshot());p.restore(from.back());from.pop_back();later();
 }
 TextButton* button(String name,Rect r,std::function<void()> fn,bool down=false){
  auto u=put(new TextButton(name),r);u->setToggleState(down,dontSendNotification);u->onClick=fn;return u;
 }
 void toggle(String id,String title,Rect r){
  auto u=put(new TextButton(title),r);u->setClickingTogglesState(true);
  u->addMouseListener(this,false);buttons.push_back(std::make_unique<AP::ButtonAttachment>(p.parameters,id,*u));
 }
 void choice(String id,Rect r){
  auto u=put(new ComboBox,r);auto* a=dynamic_cast<AudioParameterChoice*>(p.parameters.getParameter(id));
  u->addItemList(a->choices,1);u->addMouseListener(this,false);boxes.push_back(std::make_unique<AP::ComboBoxAttachment>(p.parameters,id,*u));
 }
 void dial(String id,Rect r,bool fader=false){
  auto s=put(new Slider,r);s->setName(id);s->setTooltip(p.parameters.getParameter(id)->getName(60)+" • Shift for fine adjustment, double-click to reset");s->setSliderStyle(fader?Slider::LinearVertical:Slider::RotaryHorizontalVerticalDrag);
  s->setTextBoxStyle(Slider::TextBoxBelow,false,jmin(86,r.getWidth()-3),21);
  s->setColour(Slider::textBoxOutlineColourId,Colour(0xff474753));
  auto* a=p.parameters.getParameter(id);
  s->setDoubleClickReturnValue(true,a->convertFrom0to1(a->getDefaultValue()));
  s->addMouseListener(this,true);
  sliders.push_back(std::make_unique<AP::SliderAttachment>(p.parameters,id,*s));
  s->setTextValueSuffix(units(id));s->setNumDecimalPlacesToDisplay(id.startsWith("q")?2:id.startsWith("freq")?0:1);
  s->setVelocityModeParameters(.8,1,0,true,ModifierKeys::shiftModifier);
 }
 void switchPreset(int index){
  checkpoint();if(index<int(recipes().size()))p.factory(index);
  else if(auto x=parseXML(users[index-int(recipes().size())])){if(p.restore(ValueTree::fromXml(*x))){p.current=-1;chosen=users[index-int(recipes().size())];status="Loaded  /  "+users[index-int(recipes().size())].getFileNameWithoutExtension();}}
  later();
 }
 void save(){
  folder().createDirectory();chooser=std::make_unique<FileChooser>("Save vocal preset",folder(),"*.kkvpreset");
  chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,
   [this](const FileChooser& c){
    auto f=c.getResult();if(f==File())return;
    f=f.withFileExtension("kkvpreset");
    if(f.existsAsFile()&&f!=c.getResult()){status="Select the existing preset to overwrite";return;}
    status=p.snapshot().createXml()->writeTo(f)?"Saved  /  "+f.getFileNameWithoutExtension():"Could not save";later();
   });
 }
 void manage(){
  PopupMenu menu;menu.addItem(1,"Save as...",true);menu.addItem(2,"Open preset...");menu.addItem(3,"Show preset folder");
  auto i=presets->getSelectedItemIndex()-int(recipes().size());File existing=isPositiveAndBelow(i,users.size())?users[i]:File();
  menu.addItem(4,"Move selected preset to Recycle Bin",existing.existsAsFile());
  menu.showMenuAsync(PopupMenu::Options(),[self=SafePointer<Panel>(this),existing](int cmd){
   if(!self)return;
   if(cmd==1)self->save();
   if(cmd==2){
    self->chooser=std::make_unique<FileChooser>("Open vocal preset",folder(),"*.kkvpreset");
    self->chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[self](const FileChooser& c){
     if(self&&c.getResult().existsAsFile())if(auto x=parseXML(c.getResult())){self->checkpoint();self->p.restore(ValueTree::fromXml(*x));self->later();}
    });
   }
   if(cmd==3){folder().createDirectory();folder().revealToUser();}
   if(cmd==4&&existing.existsAsFile()){
    AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Remove user preset?",existing.getFileName(),"Remove","Cancel",self,ModalCallbackFunction::create([self,existing](int result){if(self&&result){existing.moveToTrash();self->later();}}));
   }
  });
 }
 void refresh(){
  clear();lastRevision=p.revision;
  presets=put(new ComboBox,{291,18,282,34});int i=0;
  for(auto& rec:recipes())presets->addItem(rec.name,++i);
  users=folder().findChildFiles(File::findFiles,false,"*.kkvpreset");users.sort();
  for(auto& f:users)presets->addItem("User  /  "+f.getFileNameWithoutExtension(),++i);
  presets->setTextWhenNothingSelected("Current session");presets->setSelectedItemIndex(p.current<0&&users.contains(chosen)?int(recipes().size())+users.indexOf(chosen):p.current.load(),dontSendNotification);
  presets->onChange=[this]{if(presets->getSelectedItemIndex()>=0)switchPreset(presets->getSelectedItemIndex());};
  for(int s:{-1,1})button(s<0?"<":">",{s<0?253:578,18,32,34},[this,s]{int n=presets->getNumItems();switchPreset((jmax(0,presets->getSelectedItemIndex())+n+s)%n);});
  button("Save  +",{618,18,72,34},[this]{manage();});
  ab=button(alternate?"B  /  A":"A  /  B",{710,18,65,34},[this]{auto now=p.snapshot();p.restore(compare);compare=now;alternate=!alternate;later();},alternate);
  button("Undo",{781,18,59,34},[this]{history(true);});
  button("Redo",{846,18,59,34},[this]{history(false);});
  themes=put(new ComboBox,{924,18,139,34});themes->addItemList(Suite::themes(),1);themes->setTooltip("Interface theme");
  themes->setSelectedItemIndex(theme,dontSendNotification);
  themes->onChange=[this]{theme=themes->getSelectedItemIndex();skin.theme(theme);Suite::save("KingKVox",theme);sendLookAndFeelChange();later();};
  toggle("fxEnabled","FX ON",{1073,18,89,34});
  dial("input",{16,386,88,124});dial("output",{1070,137,94,373},true);
  for(int j=0;j<4;j++)button(StringArray{"Pitch","EQ","Scope","Spectrum"}[j],{317+j*101,94,96,27},[this,j]{monitor=j;later();},monitor==j);
  toggle(enable[active],"Enabled",{940,343,104,29});
  auto ids=StringArray::fromTokens(groups[active]," ","");labels=StringArray::fromTokens(captions[active],"|","");
  int width=jmin(148,919/ids.size());
  for(int j=0;j<ids.size();j++){
   int x=590-width*ids.size()/2+j*width;caption.add({x,380,width,21});dial(ids[j],{x+3,402,width-6,124});
  }
  if(active==Pitch){
   choice("mode",{298,343,122,29});choice("pitchKey",{429,343,78,29});choice("pitchScale",{516,343,123,29});
   toggle("custom","Custom",{649,343,89,29});toggle("formant","Formants",{746,343,110,29});
   for(int j=0;j<12;j++)toggle(maskKey(j),notes[j],{336+42*j,278,39,27});
  }
  if(active==Comp){choice("model",{300,343,164,29});toggle("auto","Auto makeup",{474,343,126,29});}
  if(active==ColourStage)choice("sat",{300,343,176,29});
  if(active==Echo){choice("echoType",{299,343,142,29});toggle("sync","Sync",{451,343,80,29});choice("division",{540,343,142,29});}
  if(active==Space)choice("verbType",{300,343,176,29});
  repaint();
 }
 Rect block(int index)const{return {17+index*96,587,92,74};}
 int indexAt(Point<int> Pt)const{for(int j=0;j<Count;j++)if(block(j).contains(Pt))return j;return -1;}
 Rect plot()const{return {320,137,509,active==Pitch?130:161};}
 Point<float> eqPos(int j)const{
  auto r=plot();auto id=String(j+1);return {r.getX()+r.getWidth()*std::log(p.val("freq"+id)/30)/std::log(600.f),r.getCentreY()-p.val("gain"+id)*r.getHeight()/40};
 }
 void mouseDown(const MouseEvent& e)override{
  if(e.originalComponent!=this){checkpoint();return;}
  auto pt=e.getPosition();int i=indexAt(pt);
  if(i>=0){
   int id=i==Limit?int(Limit):unpack(p.order)[i];
   if(pt.y>=633||e.mods.isRightButtonDown()){checkpoint();p.set(enable[id],1-p.val(enable[id]));return;}
   drag=i;hover=i;dragging=false;return;
  }
  if(monitor==1&&plot().expanded(7).contains(pt)){
   for(int j=0;j<3;j++)if(eqPos(j).getDistanceFrom(pt.toFloat())<14){
    edit=j;checkpoint();auto k=String(j+1);for(auto key:{"freq","gain"})p.parameters.getParameter(key+k)->beginChangeGesture();return;
   }
  }
 }
 void mouseDrag(const MouseEvent& e)override{
  if(e.originalComponent!=this)return;
  if(edit>=0){
   auto r=plot();String id=String(edit+1);
   auto change=[&](String n,float v){auto x=p.parameters.getParameter(n+id);x->setValueNotifyingHost(x->convertTo0to1(v));};
   change("freq",30.f*std::pow(600.f,jlimit(0.f,1.f,float(e.x-r.getX())/r.getWidth())));
   change("gain",jlimit(-18.f,18.f,float(r.getCentreY()-e.y)*40/r.getHeight()));repaint();
  }else if(drag>=0&&drag<Limit&&e.getDistanceFromDragStart()>5){dragging=true;hover=jlimit(0,int(Limit)-1,(e.x-17)/96);repaint();}
 }
 void mouseUp(const MouseEvent& e)override{
  if(e.originalComponent!=this)return;
  if(edit>=0){for(auto key:{"freq","gain"})p.parameters.getParameter(key+String(edit+1))->endChangeGesture();edit=-1;return;}
  if(drag<0)return;
  auto chain=unpack(p.order);active=drag==Limit?int(Limit):chain[drag];
  if(dragging&&hover!=drag&&e.y>552&&e.y<684){
   checkpoint();int step=hover>drag?1:-1;
   for(int i=drag;i!=hover;i+=step)std::swap(chain[i],chain[i+step]);
   p.order=pack(chain);
  }
  if(active==EQ)monitor=1;else if(active==Pitch)monitor=0;
  drag=hover=-1;dragging=false;later();
 }
 void timerCallback()override{
  if(lastRevision!=p.revision.load())refresh();
  for(int j=0;j<5;j++){
   float now=j<2?jmax(0.f,60+level(j?p.outputPeak.load():p.inputPeak.load())):p.reduction[j-2].load();
   meters[j]=jmax(now,meters[j]*.92f);
   if(j<2)peak[j]=jmax(peak[j]-.35f,now);
  }
  for(auto* component:items){
   auto id=component->getName();
   if(auto s=dynamic_cast<Slider*>(component)){
    bool enabled=true;
    if(id=="bias"||id=="tone")enabled=p.val("sat")>0;
    if(id=="time")enabled=!p.val("sync");
    if(id=="bpm")enabled=p.val("sync")&&p.hostBpm==0;
    s->setEnabled(enabled);
   }
  }
  if(monitor==3){
   auto pos=p.analysisPosition.load();spectrum.fill(0);
   for(int j=0;j<2048;j++)spectrum[j]=p.analysis[(pos+j)&2047]*(.5f-.5f*std::cos(j*.00306946f));
   fft.performFrequencyOnlyForwardTransform(spectrum.data());
  }
  repaint();
 }
 void label(Graphics& g,String text,Rect r,float height,Colour ink,bool title=false,int align=Justification::centred){
  g.setColour(ink);g.setFont(skin.font(height,title));g.drawFittedText(text,r,align,1,.72f);
 }
 void box(Graphics& g,Rect r,Colour col,float radius=6){
  g.setColour(col);g.fillRoundedRectangle(r.toFloat(),radius);g.setColour(Colour(0xff44444f));g.drawRoundedRectangle(r.toFloat(),radius,1);
 }
 void bolt(Graphics& g,int x,int y){
  g.setGradientFill(ColourGradient(muted,x-5,y-5,well,x+4,y+4,false));g.fillEllipse(x-5,y-5,10,10);g.setColour(well);g.drawLine(x-2,y+2,x+2,y-2,1.5f);
 }
 void graph(Graphics& g){
  auto r=plot();auto a=skin.accent;
  Graphics::ScopedSaveState saved(g);g.reduceClipRegion(r.expanded(6));
  for(int j=0;j<=12;j++){g.setColour(Colour(0xff262633));g.drawVerticalLine(r.getX()+r.getWidth()*j/12,r.getY(),r.getBottom());}
  for(int j=0;j<=6;j++){g.setColour(Colour(0xff252531));g.drawHorizontalLine(r.getY()+r.getHeight()*j/6,r.getX(),r.getRight());}
  if(monitor==0){
   float hz=p.detected.load(),to=p.target.load();
   label(g,"DETECTED",{326,149,139,22},14,muted);label(g,noteName(hz),{325,172,140,52},49,white,true);
   label(g,hz>0?String(hz,1)+" Hz":"Listening",{325,230,140,23},16,muted);
   label(g,"TARGET",{684,149,139,22},14,muted);label(g,noteName(to),{684,172,137,52},49,a,true);
   label(g,to>0?String(to,1)+" Hz":"No note",{684,230,139,23},16,muted);
   float cents=hz>0&&to>0?1200*std::log2(to/hz):0;
   for(int j=-10;j<=10;j++){g.setColour(j==0?a:muted);g.fillRect(574+j*9,200,j==0?3:1,j%5?10:19);}
   label(g,hz>0&&to>0?String(cents,1)+" ct":"PITCH",{463,151,225,39},24,white,true);
   label(g,"CONFIDENCE    "+String(int(p.confidence*100))+"%",{463,229,225,26},14,a);
   return;
  }
  Peak bands[3];if(monitor==1)for(int i=0;i<3;i++){auto id=String(i+1);bands[i].tune(p.analysisRate,p.val("freq"+id),p.val("gain"+id),p.val("q"+id));}
  Path line;int position=p.scopePosition.load();
  for(int j=0;j<=r.getWidth();j++){
   float t=float(j)/r.getWidth(),y=0;double hz=30*std::pow(600.,t);
   if(monitor==1){for(auto& band:bands)y+=float(band.response(p.analysisRate,hz))/40;}
   if(monitor==2)y=p.scope[(position+int(255*t))&255]*.48f;
   if(monitor==3){int bin=jlimit(1,1023,int(hz*2048/p.analysisRate));y=.5f+jlimit(-1.f,0.f,level(spectrum[bin]/512)/80);}
   float x=float(r.getX()+j),py=r.getCentreY()-y*r.getHeight();
   if(j==0)line.startNewSubPath(x,py);else line.lineTo(x,py);
  }
  g.setColour(a.withAlpha(.15f));g.strokePath(line,PathStrokeType(7));g.setColour(a);g.strokePath(line,PathStrokeType(2));
  if(monitor==1){
   for(int j=0;j<3;j++){auto q=eqPos(j);g.setColour(well);g.fillEllipse(q.x-8,q.y-8,16,16);g.setColour(a);g.fillEllipse(q.x-5,q.y-5,10,10);}
   label(g,"30 Hz                 150                  750                  3.7k                   18k",r.removeFromBottom(20),13,muted);
  }
 }
 void paint(Graphics& g)override{
  auto a=skin.accent;g.fillAll(base);
  g.setGradientFill(ColourGradient(Colour(0xff24242c),0,0,base,0,70,false));g.fillRect(0,0,1180,68);
  skin.brand(g,"VOX","Vocal Processor");
  g.setColour(a);g.fillRect(0,68,1180,2);
  box(g,{119,82,942,240},well);
  g.drawImage(mic,Rectangle<float>(123,85,181,234),RectanglePlacement::fillDestination);
  g.setColour(a);g.fillRect(304,88,2,228);
  graph(g);
  if(active==Pitch)label(g,"MASK",{307,277,30,28},11,muted);
  else label(g,monitor==1?"Drag EQ points":"POST FX",{720,94,115,26},14,muted);
  label(g,"GAIN REDUCTION",{852,97,193,28},16,white,true);
  for(int j=0;j<3;j++){
   int y=139+54*j;float v=meters[j+2];label(g,StringArray{"COMP","DE-ESS","LIMIT"}[j],{862,y,92,20},14,muted,false,Justification::left);
   label(g,String(v,1)+" dB",{954,y,84,20},14,white,false,Justification::right);
   for(int k=0;k<30;k++){g.setColour(k<v*1.5f?a:steel);g.fillRect(862+k*6,y+25,4,10);}
  }
  label(g,p.hostBpm>0?"HOST    "+String(p.hostBpm.load(),1)+" BPM":"LOCAL    "+String(p.val("bpm"),0)+" BPM",{858,298,184,17},13,muted);
  for(int j=0;j<2;j++){
   int x=j?1069:10;box(g,{x,82,101,454},Colour(0xff1c1c24));
   label(g,j?"OUTPUT":"INPUT",{x+2,96,96,25},17,white,true);
   int steps=j?52:40;
   for(int i=0;i<steps;i++){
    float t=float(i)/steps;bool on=meters[j]>60*t;
    g.setColour(on?(t>.94f?Colour(0xffff6378):t>.83f?Colour(0xffffc470):a):steel);
    g.fillRect(x+(j?77:22),135+(steps-1-i)*5,j?9:29,4);
   }
   if(!j)for(int k=0;k<=5;k++)label(g,String(-12*k),{x+55,124+k*39,37,22},13,muted);
   label(g,peak[j]<.01f?"-inf":String(peak[j]-60,1)+" dB",{x, j?511:349,100,22},14,peak[j]>=60?Colour(0xffff6072):muted);
  }
  box(g,{119,333,942,203},steel);
  g.setTiledImageFill(grain,0,0,1);g.fillRoundedRectangle(Rect(121,335,938,199).toFloat(),6);
  bolt(g,134,351);bolt(g,134,519);bolt(g,1045,519);
  label(g,String(names[active]).toUpperCase(),{148,342,144,30},20,a,true,Justification::left);
  for(int j=0;j<labels.size();j++)label(g,labels[j],caption[j],15,white);
  label(g,"SIGNAL CHAIN",{20,547,184,25},16,white,true,Justification::left);
  label(g,"Drag to reorder     /     Click light to bypass     /     Limiter stays last",{195,547,580,25},15,muted,false,Justification::left);
  label(g,status,{778,547,384,25},15,a,false,Justification::right);
  auto chain=unpack(p.order);
  g.setColour(a.darker());g.fillRect(21,617,1136,3);
  for(int i=0;i<Count;i++){
   int id=i==Limit?int(Limit):chain[i];auto r=block(i);bool live=p.val(enable[id])>.5f;
   box(g,r,id==active?a.darker(1.5f):Colour(0xff202028));
   if(id==active){g.setColour(a);g.drawRoundedRectangle(r.toFloat(),6,2);}
   label(g,String(i+1).paddedLeft('0',2),r.withHeight(21),12,id==active?a:muted);
   label(g,names[id],r.withTrimmedTop(19).withHeight(24),15,live?white:muted,true);
   g.setColour(well);g.fillRoundedRectangle(r.getCentreX()-23,r.getY()+49,46,18,8);
   g.setColour(live?a:steel);g.fillEllipse(r.getCentreX()-5,r.getY()+53,10,10);
  }
  if(dragging){g.setColour(white);g.fillRect(block(hover).getX()+(hover>drag?93:-3),582,3,86);}
  skin.footer(g,"KKV     0.5.1",673);
  label(g,String(p.analysisRate.load()/1000,1)+" kHz     /     "+String(p.getLatencySamples())+" samples   "+(p.val("fxEnabled")?"":"  BYPASS"),{774,672,385,23},14,muted,false,Justification::right);
 }
};
KingKVoxAudioProcessorEditor::KingKVoxAudioProcessorEditor(Processor& p):AudioProcessorEditor(p),panel(std::make_unique<Panel>(p)){
 addAndMakeVisible(*panel);panel->setSize(1180,704);setResizable(true,true);setResizeLimits(885,528,1770,1056);
 getConstrainer()->setFixedAspectRatio(1180./704);setSize(1180,704);
}
KingKVoxAudioProcessorEditor::~KingKVoxAudioProcessorEditor()=default;
void KingKVoxAudioProcessorEditor::resized(){panel->setTransform(AffineTransform::scale(getWidth()/1180.f,getHeight()/704.f));}
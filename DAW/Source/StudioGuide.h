#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#endif
#include "StudioCurriculum.h"
#include "StudioLessonModel.h"
class StudioGuide : public DocumentWindow {
  static constexpr int defaultWidth=975, defaultHeight=496;
  struct Page : Component {
    static Colour colour(uint32 value){return KksTheme::workspace(Colour(value));}
    Colour bg=colour(0xff131217), panel=colour(0xff201e28),
      border=colour(0xff3d3946), gold=colour(0xffe5bb70),
      muted=colour(0xffb7b3c0), ink=colour(0xfff7f5fa), violet=colour(0xffb892d4);
    void lookAndFeelChanged() override {
      bg=colour(0xff131217);panel=colour(0xff201e28);border=colour(0xff3d3946);
      muted=colour(0xffb7b3c0);ink=colour(0xfff7f5fa);repaint();
    }
    struct Button : TextButton {
      bool selected=false, primary=false, sidebarItem=false, card=false, closeIcon=false;
      using TextButton::TextButton;
      void paintButton(Graphics& g,bool over,bool down) override {
        auto r=getLocalBounds().toFloat().reduced(1);
        if(closeIcon){
          g.setColour(Colour(0xffb7b3c0));
          float x=r.getCentreX(),y=r.getCentreY();
          g.drawLine(x-5,y-5,x+5,y+5,1.6f);g.drawLine(x-5,y+5,x+5,y-5,1.6f);
          return;
        }
        if(!card&&(!sidebarItem||selected||over||down)){
        g.setColour(Colour(primary?0xffd5aa50:selected?0xff382f3b:over?0xff2b2733:0xff19181f).brighter(down?.15f:0.f));
        g.fillRoundedRectangle(r,9);
        if(!sidebarItem){g.setColour(KksTheme::workspace(Colour(0xff3d3946)));g.drawRoundedRectangle(r,9,1);}
        }
        g.setColour(Colour(primary?0xff161318:selected?0xffe5bb70:0xffedeaf2));
        g.setFont(FontOptions("Segoe UI",card?27.f:18.f,Font::plain));
        auto textArea=getLocalBounds().reduced(12,0);
        if(card){
          textArea.removeFromLeft(54);
          auto arrow=textArea.removeFromRight(25).toFloat().getCentre();
          g.setColour(Colour(0xffe5bb70));g.drawLine(arrow.x-4,arrow.y-5,arrow.x+1,arrow.y,1.7f);
          g.drawLine(arrow.x+1,arrow.y,arrow.x-4,arrow.y+5,1.7f);g.setColour(KksTheme::workspace(Colours::white));
          textArea.setHeight(55);
        }
        g.drawFittedText(getButtonText(),textArea,card||sidebarItem?Justification::centredLeft:Justification::centred,2,1.f);
        if(hasKeyboardFocus(false)){g.setColour(Colour(0xffe5bb70));g.drawRoundedRectangle(r.reduced(2),7,1);}
      }
    };
    struct Canvas : Component {
      Page& page;
      explicit Canvas(Page& p):page(p){}
      void paint(Graphics& g) override {page.paintContent(g);}
    };
    bool learning;
    struct Lesson {String title, illustration, text;int chapter;};
    std::vector<Lesson> course;
    StringArray chapters;

    Component navigationBody;
    Viewport navigation;
    TextEditor search;
    int index=0;
    StudioLessonModel model;
    Image lessonImage;
    Image screenshotFor(const String& title)const{
      const StringArray names{"Tiara EQ","Sceptre Saturator","Royal Gate","Regalia De-Esser","Monarch Pitch","Majesty Vox Leveler","Sovereign Denoiser","Dynasty Half-Time","Imperial Limiter","Crown Compressor","Crown Reverb","Crown Delay"};
      int n=names.indexOf(title);String resource;
      if(n>=0)resource="GuideFx"+number(n+1)+"_png";
      else {
        const StringArray details{"Universal plugin wrapper","Wrapper settings and focus","Sample properties and waveform","Sample envelope and filter","Sample tuning and root note"};
        n=details.indexOf(title);if(n>=0)resource="GuideDetail"+number(n+1)+"_png";
      }
      if(resource.isEmpty())return {};
      int size=0;auto* data=BinaryData::getNamedResource(resource.toRawUTF8(),size);
      return data?ImageCache::getFromMemory(data,size):Image();
    }
    File learningState=File::getSpecialLocation(File::userApplicationDataDirectory)
      .getChildFile("KingKStudio").getChildFile("LearningCenter.txt");
    int chapterNumber()const{return course.empty()?0:course[size_t(index)].chapter;}
    int lessonNumber()const{
      int n=0;
      for(int i=0;i<=index;++i)if(course[size_t(i)].chapter==chapterNumber())++n;
      return n;
    }
    int lessonCount()const{
      return int(std::count_if(course.begin(),course.end(),[this](auto& l){return l.chapter==chapterNumber();}));
    }
    static String number(int n){return String(n).paddedLeft('0',2);}
    static String letter(int n){return String::charToString(juce_wchar('A'+n-1));}
    String illustration()const{return course[size_t(index)].illustration;}
    bool isSoundstage()const{
      auto id=illustration();
      return id=="@stereo"||id=="@rock"||id=="@pop"||id=="@hiphop"||id=="@acoustic";
    }
    void buildCourse(){
      for(auto* content:curriculum)for(auto row:StringArray::fromLines(String::fromUTF8(content))){
        row=row.trim();if(row.isEmpty())continue;
        if(row.startsWithChar('#')){chapters.add(row.substring(1));continue;}
        auto cells=StringArray::fromTokens(row,"|","");
        if(cells.size()==3&&!chapters.isEmpty())course.push_back({cells[0],cells[1],cells[2],chapters.size()-1});
      }
    }
    void rebuildNavigation(){
      nav.clear();

      auto query=search.getText().trim();
      for(int ch=0;ch<chapters.size();++ch){
        int first=-1;
        for(int i=0;i<int(course.size());++i)if(course[size_t(i)].chapter==ch){first=i;break;}
        if(first<0)continue;
        if(query.isEmpty()){
          auto* b=nav.add(new Button(number(ch+1)+"  "+chapters[ch]));
          navigationBody.addAndMakeVisible(b);b->sidebarItem=true;b->selected=ch==chapterNumber();
          b->onClick=[this,first,ch]{if(ch!=chapterNumber())selectFromSidebar(first);};
          if(ch!=chapterNumber())continue;
        }
        int n=0;
        for(int i=first;i<int(course.size())&&course[size_t(i)].chapter==ch;++i){
          auto& lesson=course[size_t(i)];++n;
          if(query.isNotEmpty()&&!(lesson.title+" "+lesson.text+" "+chapters[ch]).containsIgnoreCase(query))continue;
          auto* b=nav.add(new Button((query.isEmpty()?letter(n):number(ch+1)+"."+letter(n))+"  "+lesson.title));
          b->setTooltip(lesson.title);navigationBody.addAndMakeVisible(b);b->sidebarItem=true;
          b->selected=i==index;b->onClick=[this,i]{selectFromSidebar(i);};
          if(i==index)navigationTarget=nav.size()-1;

        }
      }
      if(nav.isEmpty()){
        auto* empty=nav.add(new Button("No lessons found"));navigationBody.addAndMakeVisible(empty);empty->setEnabled(false);
      }
    }
    void selectFromSidebar(int item){
      auto page=Component::SafePointer<Page>(this);
      MessageManager::callAsync([page,item]{if(page!=nullptr)page->select(item);});
    }
    int navigationTarget=0;
    Button expansion{"Install free expansions"}, close{"×"}, previous{String::charToString(0x2190)+"  Previous"}, next{"Next lesson  "+String::charToString(0x2192)}, reset{"Reset pan"}, resource{"Open resource catalog  "+String::charToString(0x2192)}, status{"Open content status  "+String::charToString(0x2192)};
    struct PanLook : LookAndFeel_V4 {
      void drawLinearSlider(Graphics& g,int x,int y,int width,int height,float position,float,float,
                            Slider::SliderStyle,Slider&) override {
        float cy=y+height*.5f;
        g.setColour(KksTheme::workspace(Colour(0xff2a2830)));g.fillRoundedRectangle(float(x),cy-3,float(width),6,3);
        g.setColour(Colour(0xfffdfcfe));g.fillRoundedRectangle(position-21,cy-12,42,24,12);
      }
    };
    PanLook panLook;
    Slider pan;
    ComponentDragger windowDrag;
    Viewport scroll;
    Canvas canvas{*this};
    OwnedArray<Button> nav, cards;
    StringArray groups{"Overview","Virtual Instruments","Effects & Processing","Drum Libraries","Samples & Loops","MIDI Packs","User Libraries","Installation Guide"};
    StringArray cardText{"Discover new sounds and playable instruments.","Expand your mixing and mastering toolkit.","Explore acoustic and electronic drum kits.","Build your collection of production-ready sounds.","Find MIDI phrases, patterns and grooves."};

    explicit Page(bool learn,File state={}):learning(learn){
      if(state!=File{})learningState=state;
      addAndMakeVisible(close);close.closeIcon=true;close.setTitle("Close");close.onClick=[this]{if(auto* window=findParentComponentOfClass<DocumentWindow>())window->closeButtonPressed();};
      addAndMakeVisible(scroll);scroll.setViewedComponent(&canvas,false);scroll.setScrollBarsShown(true,false);scroll.getVerticalScrollBar().setColour(ScrollBar::thumbColourId,border);
      for(int i=0;i<(learning?0:groups.size());++i){
        auto* b=nav.add(new Button(groups[i]));
        addAndMakeVisible(b);b->sidebarItem=true;b->onClick=[this,i]{select(i);};
      }
      if(learning){
        buildCourse();
        canvas.addAndMakeVisible(model);
        addAndMakeVisible(search);search.setTitle("Search lessons");search.setTextToShowWhenEmpty("Search lessons",muted);
        search.setColour(TextEditor::backgroundColourId,panel);search.setColour(TextEditor::textColourId,ink);
        search.setColour(TextEditor::outlineColourId,border);search.setColour(TextEditor::focusedOutlineColourId,gold);
        addAndMakeVisible(navigation);navigation.setViewedComponent(&navigationBody,false);
        navigation.setScrollBarsShown(true,false);navigation.getVerticalScrollBar().setColour(ScrollBar::thumbColourId,border);
        search.onTextChange=[this]{rebuildNavigation();resized();navigation.setViewPosition(0,0);};
        addAndMakeVisible(previous);addAndMakeVisible(next);canvas.addAndMakeVisible(reset);
        next.primary=true;previous.onClick=[this]{select(index-1);};next.onClick=[this]{select(index+1);};
        canvas.addAndMakeVisible(pan);pan.setTitle("Pan position");pan.setLookAndFeel(&panLook);pan.setSliderStyle(Slider::LinearHorizontal);
        pan.setTextBoxStyle(Slider::NoTextBox,false,0,0);pan.setRange(-100,100,1);
        pan.setColour(Slider::thumbColourId,Colours::white);pan.setColour(Slider::trackColourId,border);
        pan.onValueChange=[this]{canvas.repaint();};reset.onClick=[this]{pan.setValue(0);};
      }else{
        for(int i=1;i<=cardText.size();++i){
          auto* b=cards.add(new Button(groups[i]));canvas.addAndMakeVisible(b);b->card=true;
          b->setTooltip(cardText[i-1]);b->onClick=[this,i]{select(i);};
        }
        canvas.addAndMakeVisible(resource);canvas.addAndMakeVisible(status);canvas.addAndMakeVisible(expansion);
        expansion.onClick=[]{
          auto helper=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory().getChildFile("CrownUpdates.exe");
          if(!helper.existsAsFile()||!helper.startAsProcess("--expansions"))
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"CrocellKit","The expansion installer is unavailable.");
        };
        resource.onClick=[]{File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Catalog.html").startAsProcess();};
        status.onClick=[]{
          auto file=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("KingKStudio/Content/Library.txt");
          if(!file.existsAsFile()||!file.startAsProcess())AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Content status","Content is being indexed. Please retry shortly.");
        };
      }
      select(learning?learningState.loadFileAsString().getIntValue():0);
    }
    ~Page() override {pan.setLookAndFeel(nullptr);}
    void select(int item){
      index=jlimit(0,learning?int(course.size())-1:nav.size()-1,item);
      if(learning){
        const auto& lesson=course[size_t(index)];
        lessonImage=screenshotFor(lesson.title);
        model.configure(lesson.chapter,lesson.title,lesson.illustration);
        model.setVisible(!lessonImage.isValid()&&!isSoundstage()&&lesson.illustration!="@pan");
        navigationTarget=0;
        rebuildNavigation();
        if(learningState.getParentDirectory().createDirectory().wasOk())learningState.replaceWithText(String(index));
      }else for(int i=0;i<nav.size();++i){nav[i]->selected=i==index;nav[i]->repaint();}
      resized();
      if(learning&&search.getText().isEmpty())navigation.setViewPosition(0,jmax(0,navigationTarget*55-110));
      scroll.setViewPosition(0,0);canvas.repaint();repaint();
    }
    void mouseDown(const MouseEvent& e) override {
      if(e.y<58&&e.mods.isLeftButtonDown())
        if(auto* window=findParentComponentOfClass<DocumentWindow>())windowDrag.startDraggingComponent(window,e);
    }
    void mouseDrag(const MouseEvent& e) override {
      if(e.getMouseDownY()<58&&e.mods.isLeftButtonDown())
        if(auto* window=findParentComponentOfClass<DocumentWindow>())windowDrag.dragComponent(window,e,nullptr);
    }
    int sidebar()const{return jlimit(172,224,getWidth()/4);}
    static constexpr int footerHeight=72;
    struct LessonLayout {
      int titleY=35,titleHeight=0,visualY=0,visualHeight=0,headingY=0,textY=0;
      int tipY=0,tipTextY=0,height=0;
    };
    String lessonTitle()const{return illustration()=="@pan"?"Experiment with panning":course[size_t(index)].title;}
    String quickTip()const{
      if(illustration()=="@inserts")return "Start with a few effects. You can leave unused insert slots empty.";
      if(!isSoundstage())return {};
      if(illustration()=="@stereo")return "Record two separate rhythm guitar performances and pan them opposite each other.";
      return "Compare the image with your arrangement to decide which source should be the focus.";
    }
    TextLayout wrapped(String value,int width,float size,Colour colour,bool bold=false)const{
      AttributedString text(value);
      text.setFont(FontOptions("Segoe UI",size,bold?Font::bold:Font::plain));
      text.setColour(colour);
      TextLayout layout;layout.createLayout(text,float(jmax(1,width)));return layout;
    }
    LessonLayout lessonLayout(int w)const{
      LessonLayout l;
      int width=w-54;
      l.titleHeight=roundToInt(std::ceil(wrapped(lessonTitle(),width,32,gold,true).getHeight()));
      l.visualY=l.titleY+l.titleHeight+8;
      l.visualHeight=lessonImage.isValid()?jlimit(170,330,roundToInt(width*float(lessonImage.getHeight())/lessonImage.getWidth())):isSoundstage()?jlimit(290,415,width*3/5):illustration()=="@pan"?220:178;
      l.headingY=l.visualY+l.visualHeight+7;
      l.textY=l.headingY+(illustration()=="@inserts"||isSoundstage()?28:0);
      if(illustration()=="@pan")l.textY+=28;
      int end=l.textY+roundToInt(std::ceil(wrapped(course[size_t(index)].text,width,18,ink).getHeight()));
      if(quickTip().isNotEmpty()){
        l.tipY=end+10;l.tipTextY=l.tipY+28;
        end=l.tipTextY+roundToInt(std::ceil(wrapped(quickTip(),width-23,18,ink).getHeight()));
      }
      l.height=end+14;return l;
    }
    void resized() override {
      if(getWidth()<sidebar()||getHeight()<58)return;
      close.setBounds(getWidth()-52,12,40,34);
      if(learning){
        search.setBounds(15,101,sidebar()-30,33);
        navigation.setBounds(11,143,sidebar()-20,getHeight()-151);
        navigationBody.setSize(jmax(1,navigation.getWidth()-13),nav.size()*55);
        for(int i=0;i<nav.size();++i)nav[i]->setBounds(4,i*55,navigationBody.getWidth()-8,49);
      }else for(int i=0;i<nav.size();++i)nav[i]->setBounds(15,101+i*48,sidebar()-30,42);
      scroll.setBounds(sidebar(),58,getWidth()-sidebar(),getHeight()-58-(learning?footerHeight:0));
      int w=jmax(300,scroll.getWidth()-16);
      canvas.setSize(w,learning?lessonLayout(w).height:index==0?784:450);
      if(learning){
        auto l=lessonLayout(w);
        model.setBounds(27,l.visualY,w-54,l.visualHeight);
        pan.setVisible(illustration()=="@pan");reset.setVisible(illustration()=="@pan");
        pan.setBounds(27,l.visualY+119,w-54,36);reset.setBounds(27,l.visualY+179,w-54,36);
        int y=getHeight()-39;
        previous.setBounds(sidebar()+24,y,114,33);
        next.setBounds(getWidth()-155,y,130,33);
        previous.setEnabled(index>0);next.setEnabled(index+1<int(course.size()));
      }else{
        for(int i=0;i<cards.size();++i){cards[i]->setVisible(index==0);cards[i]->setBounds(24,221+i*105,w-48,93);}
        resource.setBounds(25,204,w-50,46);status.setBounds(25,268,w-50,46);
        expansion.setBounds(25,332,w-50,46);expansion.setVisible(index>=1&&index<=5);
        resource.setVisible(index!=0);status.setVisible(index!=0);
      }
    }
    void label(Graphics& g,String value,Rectangle<int> r,float size,Colour c,
               bool bold=false,Justification align=Justification::centredLeft){
      g.setColour(c);g.setFont(FontOptions("Segoe UI",size,bold?Font::bold:Font::plain));g.drawFittedText(value,r,align,6,1.f);
    }
    void box(Graphics& g,Rectangle<float> r,float radius,Colour fill,Colour outline){
      g.setColour(fill);g.fillRoundedRectangle(r,radius);g.setColour(outline);g.drawRoundedRectangle(r,radius,1);
    }
    void paint(Graphics& g) override {
      box(g,getLocalBounds().toFloat().reduced(.5f),15,bg,border);
      g.setColour(panel);g.fillRect(1,14,getWidth()-2,44);
      g.setColour(colour(0xff1a191f));g.fillRect(1,58,sidebar()-1,getHeight()-60);
      g.drawImageWithin(crownLogo(),14,8,39,42,RectanglePlacement::centred);
      label(g,learning?"KingKStudio | Learning Center":"KingKStudio | Expand Your Studio",{59,7,getWidth()-120,45},26,ink,true);
      label(g,learning?"CHAPTERS":"EXPLORE",{16,65,sidebar()-26,32},14,muted);
      if(learning&&!course.empty()){
        int y=getHeight()-footerHeight,x=sidebar()+24,w=getWidth()-x-25;
        g.setColour(border);g.drawHorizontalLine(y,float(sidebar()),float(getWidth()-1));
        label(g,"Lesson "+String(lessonNumber())+" of "+String(lessonCount()),{x,y+2,w,19},17,muted);
        g.setColour(border);g.fillRoundedRectangle(float(x),y+24.f,float(w),4,2);
        g.setColour(gold);g.fillRoundedRectangle(float(x),y+24.f,w*float(lessonNumber())/lessonCount(),4,2);
      }

    }

    void paintContent(Graphics& g);
    void stereo(Graphics& g,Rectangle<float> area);
  };
public:
  bool openLesson(const String& title){
    auto* page=dynamic_cast<Page*>(getContentComponent());
    if(!page||!page->learning)return false;
    for(int i=0;i<int(page->course.size());++i)if(page->course[size_t(i)].title==title){
      page->search.clear();page->selectFromSidebar(i);return true;
    }
    return false;
  }
  explicit StudioGuide(bool learning):DocumentWindow(learning?"Learning Center":"Expand Your Studio",
      KksTheme::workspace(Colour(0xff131217)),0){
    setUsingNativeTitleBar(false);setTitleBarHeight(0);setContentOwned(new Page(learning),false);
    setResizable(true,false);setResizeLimits(660,480,1600,1300);centreWithSize(defaultWidth,defaultHeight);
  }
  static bool verify(const File& folder){
    if(!folder.createDirectory().wasOk())return false;
    auto state=folder.getChildFile("Lesson-state.txt");
    Page learning(true,state), expand(false);
    learning.setSize(defaultWidth,defaultHeight);expand.setSize(defaultWidth,defaultHeight);
    if(!crownLogo().isValid()||expand.getHeight()-expand.nav.getLast()->getBottom()<10||
       expand.getHeight()-expand.nav.getLast()->getBottom()>24)return false;
    for(auto* view:{&learning,&expand}){
      view->setSize(660,480);
      if(view->canvas.getWidth()<400)return false;
      view->scroll.setViewPosition(0,200);
      if(view->canvas.getHeight()>view->scroll.getHeight()&&view->scroll.getViewPositionY()==0)return false;
      view->setSize(defaultWidth,defaultHeight);view->scroll.setViewPosition(0,0);
    }
    if(learning.chapters.size()!=15||learning.course.empty())return false;
    auto snapshot=[&](Page& p,const String& name){
      auto stream=folder.getChildFile(name+".png").createOutputStream();
      if(!stream)return false;
      PNGImageFormat png;
      return png.writeImageToStream(p.createComponentSnapshot(p.getLocalBounds()),*stream);
    };
    std::array<int,15> counts{};
    int lessonForScroll=0;
    for(int i=0;i<int(learning.course.size());++i){
      const auto& lesson=learning.course[size_t(i)];
      if(!isPositiveAndBelow(lesson.chapter,15)||lesson.title.isEmpty()||
         lesson.illustration.isEmpty()||lesson.text.isEmpty())return false;
      ++counts[size_t(lesson.chapter)];
      learning.select(i);
      if(lesson.title=="Tiara EQ"||lesson.title=="Crown Engineer"||lesson.title=="Crown Master"||
         lesson.title=="Universal plugin wrapper"||lesson.title=="Advanced Piano Roll Tools")
        if(!snapshot(learning,"Lesson-"+lesson.title))return false;
      if(learning.index!=i||learning.lessonNumber()<1||learning.lessonNumber()>learning.lessonCount())return false;
      if(learning.model.isVisible()&&!learning.model.verify()){
        folder.getChildFile("Failure.txt").replaceWithText(lesson.title);return false;}
      if(lesson.illustration=="@inserts"&&!snapshot(learning,"Channel inserts"))return false;
      if(lesson.illustration=="@stereo"){lessonForScroll=i;if(!snapshot(learning,"Stereo field"))return false;}
      if(lesson.illustration=="@pan"){
        learning.pan.setValue(-75);if(learning.pan.getValue()!=-75)return false;
        learning.reset.onClick();if(learning.pan.getValue()!=0||!snapshot(learning,"Panning"))return false;
      }
    }
    if(std::any_of(counts.begin(),counts.end(),[](int n){return n<4;}))return false;
    Page restored(true,state);
    if(restored.index!=learning.index)return false;
    learning.search.setText("phantom",false);learning.rebuildNavigation();
    if(learning.nav.size()!=1||!learning.nav[0]->getButtonText().containsIgnoreCase("phantom"))return false;
    learning.search.clear();
    learning.select(0);
    if(Page::letter(1)!="A"||Page::letter(18)!="R"||learning.nav[1]->getButtonText().startsWith("A  ")==false)return false;
    learning.select(lessonForScroll);
    auto footer=learning.next.getBounds();
    learning.scroll.setViewPosition(0,200);
    if(learning.next.getParentComponent()!=&learning||learning.next.getBounds()!=footer||
       footer.getBottom()>learning.getHeight()||learning.scroll.getBottom()>footer.getY())return false;
    learning.select(0);learning.next.onClick();learning.previous.onClick();
    if(learning.index!=0)return false;
    for(int i=0;i<expand.groups.size();++i){
      expand.select(i);
      if(expand.index!=i||expand.resource.isVisible()!=(i!=0))return false;
    }
    expand.select(0);
    auto root=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
    for(auto name:{"Catalog.html","PluginPreviews/GuidePiano.png","PluginPreviews/GuideMixer.png","PluginPreviews/GuidePlaylist.png"})
      if(!root.getChildFile(name).existsAsFile())return false;
    if(!snapshot(expand,"Expand Your Studio"))return false;
    return folder.getChildFile("Result.txt").replaceWithText("PASS. 15 chapters, "+String(int(learning.course.size()))+
      " illustrated lessons. Model interactions and reset, navigation, search, persistence, pan reset and local resources verified.");
  }
  void closeButtonPressed() override {setVisible(false);}
  bool keyPressed(const KeyPress& key) override {
    if(key==KeyPress::escapeKey){closeButtonPressed();return true;}
    return DocumentWindow::keyPressed(key);
  }
};
inline void StudioGuide::Page::stereo(Graphics& g,Rectangle<float> area){
  Graphics::ScopedSaveState save(g);
  g.addTransform(AffineTransform::scale(area.getWidth()/640,area.getHeight()/490).translated(area.getX(),area.getY()));
  box(g,{0,0,640,490},14,colour(0xff19181f),border);
  for(int i=0;i<3;++i)label(g,StringArray{"LEFT","CENTER","RIGHT"}[i],{30+i*240,15,100,25},17,i==1?gold:muted,false,Justification::centred);
  const float dash[]{5,7};
  g.setColour(gold.withAlpha(.55f));g.drawDashedLine({320,58,320,390},dash,2,1.5f);
  for(int i=0;i<4;++i){
    Path curve;float inset=30+i*33.f, y=379-i*69.f;
    curve.startNewSubPath(inset,y);curve.quadraticTo(320,y-123,640-inset,y);
    Path dashes;PathStrokeType(1.5f).createDashedStroke(dashes,curve,dash,2);
    g.setColour(border.brighter(.2f));g.fillPath(dashes);
  }
  Path arc;arc.startNewSubPath(33,375);arc.quadraticTo(320,-222,607,375);arc.closeSubPath();
  g.setColour(muted.withAlpha(.36f));g.strokePath(arc,PathStrokeType(1.5f));
  auto pill=[&](String name,int x,int y,int w,Colour accent){
    box(g,{float(x),float(y),float(w),39},19,accent.withAlpha(.24f),accent);
    label(g,name,{x+3,y,w-6,39},16,ink,false,Justification::centred);
  };
  const auto id=illustration();
  const bool acoustic=id=="@acoustic", hiphop=id=="@hiphop", pop=id=="@pop", rock=id=="@rock";
  pill(acoustic?"Room ambience":hiphop?"Atmosphere":pop?"Pads":"Atmosphere / Pads",
       225,66,190,colour(0xff8e82bc));
  pill(acoustic?"Room mic L":hiphop?"Percussion L":"Cymbals L",156,127,112,gold);
  pill(acoustic?"Room mic R":hiphop?"Percussion R":"Cymbals R",372,127,112,gold);
  pill("Snare",263,149,114,colour(0xffbc8a70));pill("Kick",263,205,114,colour(0xffbc8a70));
  pill(acoustic?"Acoustic Guitar":hiphop?"Keys":pop?"Synth L":rock?"Guitar L":"Rhythm Guitar L",acoustic?100:57,185,162,violet);
  pill(acoustic?"Piano":hiphop?"Texture":pop?"Synth R":rock?"Guitar R":"Rhythm Guitar R",acoustic?378:421,185,162,violet);
  pill(hiphop?"808 / Bass":"Bass",263,261,114,colour(0xff75a4bc));
  pill(hiphop?"Ad-libs L":"Backing Vox",112,277,139,colour(0xff67a89e));
  pill(hiphop?"Ad-libs R":"Backing Vox",389,277,139,colour(0xff67a89e));
  pill("Lead Vocals",224,319,192,gold);
  for(float x:{47.f,549.f}){
    box(g,{x,400,43,59},5,panel,muted.withAlpha(.55f));
    g.setColour(muted);g.fillEllipse(x+16,408,11,11);g.drawEllipse(x+8,425,27,27,1.5f);
  }
  g.setColour(muted);g.fillEllipse(304,409,32,32);
  Path body;body.startNewSubPath(288,465);body.quadraticTo(320,424,352,465);body.closeSubPath();g.fillPath(body);
  label(g,"LISTENER",{250,466,140,20},15,muted,false,Justification::centred);
}

inline void StudioGuide::Page::paintContent(Graphics& g){
  int w=canvas.getWidth(), h=canvas.getHeight();
  if(!learning){
    label(g,"DISCOVER / "+groups[index].toUpperCase(),{24,20,w-48,30},16,muted);
    label(g,index==0?"Expand your creative possibilities":groups[index],{24,58,w-48,75},33,gold,true);
    label(g,index==0?"Discover additional instruments, effects and sound libraries to personalize your production experience.":index<=5?cardText[index-1]:index==6?"Review discovered content and your installed library.":"Find setup and import instructions in the resource catalog.",
          {24,136,w-48,65},19,muted);
    if(index==0)for(int i=0;i<cards.size();++i){
      float y=221.f+i*105;
      box(g,{24,y,float(w-48),93},14,panel,border);
      box(g,{35,y+21,40,45},9,colour(0xff302b39),border);
      g.setColour(i==1?colour(0xff81abc3):i==0?violet:gold);
      if(i==0){
        Path piano;piano.startNewSubPath(43,y+57);piano.lineTo(43,y+40);piano.cubicTo(46,y+26,58,y+33,62,y+40);piano.lineTo(67,y+44);piano.lineTo(67,y+57);piano.closeSubPath();g.strokePath(piano,PathStrokeType(2));
        g.drawLine(43,y+49,67,y+49,2);for(int x=49;x<66;x+=5)g.drawLine(float(x),y+49,float(x),y+55,1.5f);
      }else if(i==1){
        for(int j=0;j<3;++j){float row=y+35+j*8,x=47+j*6.f;g.drawLine(42,row,68,row,1.5f);g.drawLine(x,row-4,x,row+4,2.5f);}
      }else{
        for(int j=0;j<5;++j){float x=43+j*6.f,d=12-3*std::abs(j-2);g.drawLine(x,y+44-d,x,y+44+d,2);}
      }
      label(g,cardText[i],{88,int(y)+62,w-128,24},17,muted);
    }
    return;
  }
  box(g,{12,5,float(w-24),float(h-10)},14,bg,border);
  const auto& lesson=course[size_t(index)];
  auto l=lessonLayout(w);
  bool inserts=illustration()=="@inserts",soundstage=isSoundstage(),demo=illustration()=="@pan";
  label(g,"CHAPTER "+number(chapterNumber()+1)+" / LESSON "+letter(lessonNumber())+
        (soundstage?" / VISUALIZING YOUR MIX":""),{27,9,w-54,22},17,muted);
  wrapped(lessonTitle(),w-54,32,gold,true).draw(g,{27.f,float(l.titleY),float(w-54),float(l.titleHeight)});
  if(lessonImage.isValid()){
    g.drawImageWithin(lessonImage,27,l.visualY,w-54,l.visualHeight,RectanglePlacement::centred|RectanglePlacement::onlyReduceInSize);
  }else if(inserts||soundstage){
    if(soundstage)stereo(g,{27.f,float(l.visualY),float(w-54),float(l.visualHeight)});
    auto subtitle=inserts?"Understanding inserts":illustration()=="@stereo"?"Creating space in your mix":lesson.title;
    label(g,subtitle,{27,l.headingY,w-54,26},23,ink,true);
  }else if(demo){
    float y=float(l.visualY), mid=w*.5f, span=mid-70, x=mid+span*float(pan.getValue()/100);
    box(g,{37,y,float(w-74),89},12,panel,border);
    g.setColour(border.brighter(.6f));g.drawLine(mid-span,y+40,mid+span,y+40,2);
    const float dash[]{4,5};g.setColour(gold.withAlpha(.55f));g.drawDashedLine({mid,y+7,mid,y+77},dash,2,1);
    g.setColour(violet.withAlpha(.26f));g.fillEllipse(x-21,y+19,42,42);
    g.setColour(violet);g.drawEllipse(x-21,y+19,42,42,2);
    g.drawEllipse(x-8,y+38,11,11,2);g.drawLine(x+1,y+38,x+12,y+26,3);g.drawLine(x+5,y+42,x+16,y+30,2);
    label(g,"L",{62,l.visualY+62,27,19},14,muted);label(g,"C",{int(mid)-6,l.visualY+62,18,19},14,gold);
    label(g,"R",{w-80,l.visualY+62,20,19},14,muted);
    int amount=roundToInt(pan.getValue());
    label(g,amount==0?"Center":String(std::abs(amount))+"% "+(amount<0?"Left":"Right"),
          {27,l.visualY+91,w-54,27},24,gold,true,Justification::centred);
    int yLabel=l.visualY+155;
    label(g,"Left",{27,yLabel,82,19},16,ink);label(g,"Center",{0,yLabel,w,19},16,ink,false,Justification::centred);
    label(g,"Right",{w-109,yLabel,82,19},16,ink,false,Justification::centredRight);
    label(g,"Visual demonstration only. Does not modify your project or play audio.",{27,l.headingY,w-54,26},16,muted);
  }
  wrapped(lesson.text,w-54,18,ink).draw(g,{27.f,float(l.textY),float(w-54),float(h-l.textY)});
  if(l.tipY>0){
    g.setColour(border);g.drawHorizontalLine(l.tipY,27,float(w-27));
    g.setColour(gold);g.drawEllipse(29.f,l.tipY+10.f,12,13,1.5f);g.drawLine(32.f,l.tipY+25.f,38.f,l.tipY+25.f,2);
    label(g,"Quick tip",{50,l.tipY+3,w-77,24},20,gold,true);
    wrapped(quickTip(),w-77,18,ink).draw(g,{50.f,float(l.tipTextY),float(w-77),float(h-l.tipTextY)});
  }
}

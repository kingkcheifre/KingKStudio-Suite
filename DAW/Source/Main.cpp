#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include "Desk.h"
#include "../tests/PianoToolsCheck.h"
#include "../tests/ProjectEngineeringCheck.h"
#include "../tests/Checks.h"
#include "../tests/Load205.h"
#include "../tests/Space206.h"
#include "../tests/Royal39.h"
#include "AutomationCheck.h"
#include "CrownFinalCheck.h"
#include "CrownTargetCheck.h"
#include "CrownFourCheck.h"
#include "TiaraThreeCheck.h"
#include "HdRenderCheck.h"
#include "MixerCorrectionCheck.h"
#define NOMINMAX
#include <windows.h>
#define near
#define far
#include <commctrl.h>
#undef near
#undef far
#pragma comment(lib,"comctl32.lib")
#undef MessageBox
namespace {
// The native VST3 view may process Space through its own key dispatcher before
// the host's queued-message filter sees it. Route the physical key at the
// Windows input boundary, only while this DAW owns the foreground window.
UINT transportMessage(){
  static const UINT message=RegisterWindowMessageW(L"KingKStudio.Transport.1");
  return message;
}
LRESULT CALLBACK transportKeyboardFilter(int code,WPARAM w,LPARAM l){
  auto* input=InsertInput::current;
  if(code>=0&&input){
    auto* key=reinterpret_cast<KBDLLHOOKSTRUCT*>(l);
    if(key->vkCode==VK_SPACE){
      HWND foreground=GetForegroundWindow();
      DWORD pid=0;DWORD thread=GetWindowThreadProcessId(foreground,&pid);
      HWND root=foreground?GetAncestor(foreground,GA_ROOTOWNER):nullptr;
      if(pid!=GetCurrentProcessId()||!root||GetAncestor(foreground,GA_ROOT)!=root||!GetPropW(root,L"KingKStudio.KitReturns.1")){
        input->routedSpaceDown=false;
      }else if(w==WM_KEYUP||w==WM_SYSKEYUP){
        if(input->routedSpaceDown){input->routedSpaceDown=false;return 1;}
      }else if(w==WM_KEYDOWN||w==WM_SYSKEYDOWN){
        if(input->routedSpaceDown)return 1;
        GUITHREADINFO info{sizeof(info)};
        bool text=false;
        if(GetGUIThreadInfo(thread,&info)){
          for(HWND h=info.hwndFocus;h;h=GetParent(h)){
            wchar_t cls[80]{};GetClassNameW(h,cls,80);
            if(GetPropW(h,L"KingKStudio.TextEntry.1")||_wcsicmp(cls,L"Edit")==0||
               _wcsnicmp(cls,L"RICHEDIT",8)==0){text=true;break;}
            if(h==root)break;
          }
        }
        const bool modified=(GetAsyncKeyState(VK_CONTROL)&0x8000)||(GetAsyncKeyState(VK_SHIFT)&0x8000)||
                            (GetAsyncKeyState(VK_MENU)&0x8000)||(GetAsyncKeyState(VK_LWIN)&0x8000)||
                            (GetAsyncKeyState(VK_RWIN)&0x8000);
        if(!text&&!modified&&transportMessage()&&PostMessageW(root,transportMessage(),0,0)){
          input->routedSpaceDown=true;return 1;
        }
      }
    }
  }
  return CallNextHookEx(nullptr,code,w,l);
}
LRESULT CALLBACK insertMessageFilter(int code,WPARAM w,LPARAM l){
  auto* input=InsertInput::current;
  if(code>=0&&w==PM_REMOVE&&input){
    auto* m=reinterpret_cast<MSG*>(l);
    DWORD owner=0;GetWindowThreadProcessId(GetForegroundWindow(),&owner);
    if(owner==GetCurrentProcessId()){
      // Route Space before a native VST3 child or its JUCE controls can consume it.
      // Text entry and modal windows retain their normal keyboard behaviour.
      if((m->message==WM_KEYDOWN||m->message==WM_KEYUP)&&m->wParam==VK_SPACE){
        auto root=GetAncestor(m->hwnd,GA_ROOT);
        if(root&&GetPropW(root,L"KingKStudio.KitReturns.1")){
          bool text=false;
          for(HWND h=GetFocus();h;h=GetParent(h)){
            wchar_t cls[80]{};GetClassNameW(h,cls,80);
            if(GetPropW(h,L"KingKStudio.TextEntry.1")||
               _wcsicmp(cls,L"Edit")==0||wcsncmp(cls,L"RICHEDIT",8)==0){text=true;break;}
            if(h==root)break;
          }
          if(m->message==WM_KEYUP&&input->transportSpaceDown){
            input->transportSpaceDown=false;m->message=WM_NULL;
          }else if(m->message==WM_KEYDOWN){
            const bool repeat=(m->lParam&(1LL<<30))!=0;
            if(!repeat)input->transportSpaceDown=false;
            const bool modified=(GetKeyState(VK_CONTROL)&0x8000)||(GetKeyState(VK_SHIFT)&0x8000)||
                                (GetKeyState(VK_MENU)&0x8000)||(GetKeyState(VK_LWIN)&0x8000)||(GetKeyState(VK_RWIN)&0x8000);
            if(input->transportSpaceDown||( !text&&!modified&&input->transport&&input->transport())){
              input->transportSpaceDown=true;m->message=WM_NULL;
            }
          }
        }
      }
      switch(m->message){
        case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:case WM_XBUTTONDOWN:
        case WM_LBUTTONDBLCLK:case WM_RBUTTONDBLCLK:case WM_MBUTTONDBLCLK:case WM_XBUTTONDBLCLK:
        case WM_NCLBUTTONDOWN:case WM_NCRBUTTONDOWN:case WM_NCMBUTTONDOWN:
          input->remainder=0;if(input->clicked)input->clicked();
          if(input->clickedWindow)input->clickedWindow(m->hwnd);break;
        case WM_MOUSEWHEEL:
          if(input->wheel(static_cast<short>(HIWORD(m->wParam))))m->message=WM_NULL;
          break;
      }
    }
  }
  return CallNextHookEx(nullptr,code,w,l);
}
}
void InsertInput::start(){
  if(hook)return;
  current=this;
  hook=SetWindowsHookExW(WH_GETMESSAGE,insertMessageFilter,nullptr,GetCurrentThreadId());
  if(!hook)current=nullptr;
  else keyboardHook=SetWindowsHookExW(WH_KEYBOARD_LL,transportKeyboardFilter,GetModuleHandleW(nullptr),0);
}
bool InsertInput::containsWindow(void* parent,void* child){
  return parent&&child&&(parent==child||IsChild(static_cast<HWND>(parent),static_cast<HWND>(child)));
}
void InsertInput::raiseWindow(void* window){
  if(window)SetWindowPos(static_cast<HWND>(window),HWND_TOP,0,0,0,0,
                          SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
}
InsertInput::~InsertInput(){
  if(keyboardHook)UnhookWindowsHookEx(static_cast<HHOOK>(keyboardHook));
  if(hook)UnhookWindowsHookEx(static_cast<HHOOK>(hook));
  if(current==this)current=nullptr;
}
bool kks::nativeEntry(const juce::String& file){
  auto h=LoadLibraryExW(file.toWideCharPointer(),nullptr,DONT_RESOLVE_DLL_REFERENCES);
  if(!h)return false;
  bool ok=GetProcAddress(h,"VSTPluginMain")!=nullptr;
  FreeLibrary(h);return ok;
}
using namespace juce;
#include "DeviceProbe.h"
#include "RealtimeProfile.h"
#include "RealtimeSession.h"
#include "KKDInsertionCheck.h"
#include "FXBypassCheck.h"
#include "GuitarNullCheck.h"
#include "ProjectSignalCheck.h"
  #include "ProjectRealtimeSession.h"
struct StudioApp final : JUCEApplication {
    std::unique_ptr<RealtimeSession> realtimeSession;
    std::unique_ptr<ProjectRealtimeSession> projectRealtimeSession;
  KksHd::MenuStyle globalMenus;
  struct Splash : Component {
    Suite::Style skin;
    String stage;
    float amount = 0;
    uint32 firstPaint=0;
    void paint(Graphics &g) override {
      static const auto artwork=ImageCache::getFromMemory(BinaryData::StartupCrown_png,
                                                         BinaryData::StartupCrown_pngSize);
      g.drawImageWithin(artwork,0,0,getWidth(),getHeight(),RectanglePlacement::centred);
      const float s=getWidth()/420.f;
      g.setColour(Colour(0xffffdc91));
      g.setFont(skin.font(17*s,true));
      g.drawText("KINGKSTUDIO 3",roundToInt(110*s),roundToInt(325*s),roundToInt(200*s),
                 roundToInt(21*s),Justification::centred,true);
      g.setColour(Colour(0xffead8ad));
      g.setFont(skin.font(12*s,true));
      g.drawText("VERSION " JUCE_APPLICATION_VERSION_STRING,roundToInt(120*s),roundToInt(346*s),roundToInt(180*s),
                 roundToInt(17*s),Justification::centred,true);
      if(isShowing()&&getPeer()&&firstPaint==0)firstPaint=Time::getMillisecondCounter();
    }
    void status(String s, float f) {stage=s;amount=f;repaint();}
  };
  static String splashCheckPath() {
    if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1")
      return SystemStats::getEnvironmentVariable("KKS_SPLASH_CHECK_DIR","");
    auto marker=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("KingKStudio-splash-check.txt");
    return marker.existsAsFile()?marker.loadFileAsString().trim():String();
  }
  // Opt-in startup verification captures the composed desktop under this window.
  void captureSplash(Splash& splash) {
    auto path=splashCheckPath();
    if(!File::isAbsolutePath(path)||!splash.getPeer())return;
    File dir(path);dir.createDirectory();
    auto h=(HWND)splash.getPeer()->getNativeHandle();RECT r{};
    if(!h||!GetWindowRect(h,&r))return;
    int w=r.right-r.left,ht=r.bottom-r.top;
    if(w<=0||ht<=0||w>2048||ht>2048)return;
    HDC screen=GetDC(nullptr),mem=CreateCompatibleDC(screen);
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-ht;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;HBITMAP bmp=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(bmp&&mem&&screen){
      auto old=SelectObject(mem,bmp);
      if(BitBlt(mem,0,0,w,ht,screen,r.left,r.top,SRCCOPY|CAPTUREBLT)){
        GdiFlush();Image image(Image::RGB,w,ht,false);auto* bytes=(const uint8*)pixels;
        for(int y=0;y<ht;y++)for(int x=0;x<w;x++){
          auto* p=bytes+4*(y*w+x);image.setPixelAt(x,y,Colour::fromRGB(p[2],p[1],p[0]));
        }
        FileOutputStream out(dir.getChildFile("composed-splash.png"));out.setPosition(0);out.truncate();
        PNGImageFormat().writeImageToStream(image,out);
      }
      SelectObject(mem,old);
    }
    if(bmp)DeleteObject(bmp);
    if(mem)DeleteDC(mem);
    if(screen)ReleaseDC(nullptr,screen);
    dir.getChildFile("splash-timing.txt").replaceWithText(
      "Visible at capture: "+String(int(IsWindowVisible(h)!=0))+"\nPaint age ms: "+
      String(int(Time::getMillisecondCounter()-splash.firstPaint))+"\n");
  }
  static void dismissSplashWhenReady(std::shared_ptr<Splash> hold) {
    auto age=Time::getMillisecondCounter()-hold->firstPaint;
    if(age<2000){
      Timer::callAfterDelay(int(2000-age),[hold]{dismissSplashWhenReady(hold);});
      return;
    }
    auto path=splashCheckPath();
    if(File::isAbsolutePath(path))File(path).getChildFile("splash-timing.txt").appendText(
      "Dismiss age ms: "+String(int(age))+"\n");
    hold->setVisible(false);
  }
  void finishLaunch(bool live,std::shared_ptr<Splash> hold) {
    auto& splash=*hold;
    if(live)captureSplash(splash);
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
      if(live)dismissSplashWhenReady(hold);
      else splash.setVisible(false);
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
  void launchAfterSplashPaint(std::shared_ptr<Splash> hold) {
    if(!hold->firstPaint){
      Timer::callAfterDelay(16,[this,hold]{launchAfterSplashPaint(hold);});
      return;
    }
    // Return to the message loop after the first paint before blocking on startup.
    Timer::callAfterDelay(16,[this,hold]{finishLaunch(true,hold);});
  }
  void launch(bool live) {
    auto hold=std::make_shared<Splash>();
    auto& splash=*hold;
    splash.setName("KingKStudio 3");
    splash.setOpaque(false);
    splash.setSize(420,420);
    auto& displays=Desktop::getInstance().getDisplays();
    auto* display=displays.getDisplayForPoint(Desktop::getInstance().getMousePosition());
    if(!display)display=displays.getPrimaryDisplay();
    auto centre=display->userArea.getCentre();
    splash.setBounds(centre.x-210,centre.y-210,420,420);
    splash.addToDesktop(ComponentPeer::windowIsTemporary|ComponentPeer::windowIgnoresMouseClicks);
    if(auto* peer=splash.getPeer()){
      // Direct2D can defer the first paint until startup has finished.
      int software=peer->getAvailableRenderingEngines().indexOf("Software Renderer");
      if(software>=0)peer->setCurrentRenderingEngine(software);
      auto hwnd=(HWND)peer->getNativeHandle();
      RECT r{};
      if(hwnd&&GetClientRect(hwnd,&r)){
        auto region=CreateEllipticRgn(0,0,r.right,r.bottom);
        if(!SetWindowRgn(hwnd,region,TRUE))DeleteObject(region);
      }
    }
    splash.setAlwaysOnTop(true);
    splash.setVisible(true);
    splash.toFront(false);
    splash.status("Loading audio engine and workspace", .2f);
    if(live)Timer::callAfterDelay(1,[this,hold]{launchAfterSplashPaint(hold);});
    else finishLaunch(false,hold);
  }
  struct Window : DocumentWindow, KeyListener, Timer {
    // Native child windows are drawn above JUCE siblings. Clip them to the
    // visible part of their own viewport, including occlusion by raised panes.
    std::map<HWND, String> regions;
    bool pluginMouseDown=false;
    void timerCallback() override {
      auto &d = frame->desk;
      bool zoomed=IsZoomed((HWND)getWindowHandle())||kiosk;
      if(d.caption[1].getToggleState()!=zoomed){
        d.caption[1].setToggleState(zoomed,dontSendNotification);
        d.caption[1].setTooltip(zoomed?"Restore":"Maximize");
      }
      const bool mouseDown=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
      const bool editorClick=mouseDown&&!pluginMouseDown;
      pluginMouseDown=mouseDown;
      POINT cursor{};HWND clicked=nullptr;
      if(editorClick&&GetCursorPos(&cursor))clicked=WindowFromPoint(cursor);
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
            // Native editor HWNDs do not deliver JUCE mouse events. Raise
            // their owning pane on a real left click without taking keyboard focus.
            if(clicked&&h&&(clicked==h||IsChild(h,clicked)))pane.raise();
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

    // Retain WS_THICKFRAME and the native system commands for Windows Snap,
    // per-monitor resizing and taskbar behaviour, but draw the entire client.
    static LRESULT CALLBACK chrome(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data){
      auto& self=*reinterpret_cast<Window*>(data);
      if(transportMessage()&&msg==transportMessage()&&self.frame){
        auto& desk=self.frame->desk;
        if(desk.insertInput.transport)desk.insertInput.transport();
        return 0;
      }
      static const UINT kitMessage=RegisterWindowMessageW(L"KingKStudio.KitReturns.1");
      if(kitMessage&&msg==kitMessage&&self.frame)
        return self.frame->desk.requestKitReturns([w](void* peer){return peer==(HWND)w||IsChild((HWND)peer,(HWND)w);},int(l))?1:0;
      if(msg==WM_NCCALCSIZE){
        if(IsZoomed(h)&&!self.kiosk){
          RECT& r=*reinterpret_cast<RECT*>(l);
          MONITORINFO m{sizeof(m)};
          if(GetMonitorInfo(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&m))r=m.rcWork;
        }
        return 0;
      }
      if(msg==WM_NCHITTEST&&!self.kiosk){
        POINT p{short(LOWORD(l)),short(HIWORD(l))};ScreenToClient(h,&p);
        RECT r{};GetClientRect(h,&r);
        if(!IsZoomed(h)){
          int edge=MulDiv(6,GetDpiForWindow(h),96);
          bool left=p.x<edge,right=p.x>=r.right-edge;
          if(p.y<edge)return left?HTTOPLEFT:right?HTTOPRIGHT:HTTOP;
          if(p.y>=r.bottom-edge)return left?HTBOTTOMLEFT:right?HTBOTTOMRIGHT:HTBOTTOM;
          if(left||right)return left?HTLEFT:HTRIGHT;
        }
        auto& d=self.frame->desk;
        if(r.right&&r.bottom){
          int x=MulDiv(p.x,d.getWidth(),r.right),y=MulDiv(p.y,d.getHeight(),r.bottom);
          if(y<41&&(x<288||(x<d.getWidth()-105&&(y<8||y>=37||x>=682))))return HTCAPTION;
        }
        return HTCLIENT;
      }
      if(msg==WM_NCACTIVATE)return DefWindowProc(h,msg,w,-1);
      if(msg==WM_NCPAINT)return 0;
      return DefSubclassProc(h,msg,w,l);
    }
    bool kiosk = false;
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    LONG_PTR style{};
    Array<int> workspaceSizes(){
      Array<int> result;
      auto h=(HWND)getWindowHandle();MONITORINFO mi{sizeof(mi)};
      if(!h||!GetMonitorInfo(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi))return result;
      int w=mi.rcMonitor.right-mi.rcMonitor.left, height=mi.rcMonitor.bottom-mi.rcMonitor.top;
      for(int n:{1080,1440,2160})if(n<=height&&n*16/9<=w)result.add(n);
      return result;
    }
    bool applyWorkspaceSize(int height){
      auto h=(HWND)getWindowHandle();if(!h)return false;
      MONITORINFO mi{sizeof(mi)};
      if(!GetMonitorInfo(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi))return false;
      int mw=mi.rcMonitor.right-mi.rcMonitor.left,mh=mi.rcMonitor.bottom-mi.rcMonitor.top;
      if(height&&(height>mh||height*16/9>mw))return false;
      if(kiosk)screen();
      if(!height){ShowWindow(h,SW_MAXIMIZE);return true;}
      int width=height*16/9;
      if(width==mw&&height==mh){screen();return true;}
      ShowWindow(h,SW_RESTORE);
      int x=mi.rcMonitor.left+(mw-width)/2,y=mi.rcMonitor.top+(mh-height)/2;
      return SetWindowPos(h,nullptr,x,y,width,height,SWP_NOZORDER|SWP_NOACTIVATE)!=0;
    }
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
      RemovePropW((HWND)getWindowHandle(),L"KingKStudio.KitReturns.1");
      RemoveWindowSubclass((HWND)getWindowHandle(),chrome,1);
      removeKeyListener(this);
    }
    kks::Frame *frame;
    Window(bool live = true) : DocumentWindow(String("KingKStudio 3 v")+JUCE_APPLICATION_VERSION_STRING, Suite::base, allButtons) {
      setUsingNativeTitleBar(true);
      setResizable(true, true);
      setResizeLimits(800, 450, 16384, 10000);
      setContentOwned(frame = new kks::Frame(live && !kks::suiteProbe), true);
      auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
      auto z = jmin(1.f, float(area.getWidth() - 30) / 1280, float(area.getHeight() - 62) / 748);
      centreWithSize(int(z * 1280), int(z * 748));
      addKeyListener(this);
      auto h=(HWND)getWindowHandle();
      auto& d=frame->desk;
      d.availableResolutions=[this]{return workspaceSizes();};
      d.applyResolution=[this](int height){return applyWorkspaceSize(height);};
      if(SetWindowSubclass(h,chrome,1,reinterpret_cast<DWORD_PTR>(this))){
        SetPropW(h,L"KingKStudio.KitReturns.1",HANDLE(1));
        for(int i=0;i<3;i++){
          auto& b=d.caption[i];d.addAndMakeVisible(b);
          b.setAlwaysOnTop(true);
          b.onClick=[this,h,i]{
            if(i==2){closeButtonPressed();return;}
            if(kiosk)screen();
            ShowWindow(h,i==0?SW_MINIMIZE:IsZoomed(h)?SW_RESTORE:SW_MAXIMIZE);
          };
        }
        SetWindowPos(h,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
      }
      setVisible(true);
      ShowWindow(h,SW_MAXIMIZE);
      if(live&&!kks::suiteProbe){
        auto f=kks::root().getChildFile("display-resolution.txt");
        int height=f.loadFileAsString().getIntValue();if(height)applyWorkspaceSize(height);
      }
      startTimerHz(30);
      frame->desk.grabKeyboardFocus();
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
  };
  bool galleryMode=false;
  std::unique_ptr<Window> window;
  const String getApplicationName() override { return "KingKStudio Suite"; }
  const String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
  bool moreThanOneInstanceAllowed() override { return true; }
  // Opt-in checks for the Crown processing and state paths.
  void crownFunctionalCheck(){
    auto root=File(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""));
    auto log=root.getChildFile("Crown-functional-check.txt");log.replaceWithText("");
    int failed=0;
    auto check=[&](bool ok,String name){log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");failed+=!ok;};
    auto exercise=[&](AudioProcessor& fx,RangedAudioParameter* parameter,float a,float b,String name){
      if(!parameter){check(false,name+" parameter");return;}
      fx.prepareToPlay(48000,256);
      auto render=[&](float value){
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));fx.reset();
        std::vector<float> result(48000);
        AudioBuffer<float> buffer(2,256);MidiBuffer midi;
        for(int offset=0;offset<48000;offset+=256){
          int n=jmin(256,48000-offset);buffer.setSize(2,n,false,false,true);
          for(int i=0;i<n;++i)for(int c=0;c<2;++c){
            double t=(offset+i)/48000.;
            float s=float((.23+.14*std::sin(6.2831853*3*t))*
              (std::sin(6.2831853*220*t)+.35*std::sin(6.2831853*7100*t)));
            buffer.setSample(c,i,s*(c?.87f:1.f));
          }
          fx.processBlock(buffer,midi);
          for(int i=0;i<n;++i)result[offset+i]=buffer.getSample(0,i);
        }
        return result;
      };
      auto x=render(a),y=render(b);double diff=0;bool finite=true;
      for(size_t i=0;i<x.size();++i){finite&=std::isfinite(x[i])&&std::isfinite(y[i]);diff+=std::abs(x[i]-y[i]);}
      check(finite&&diff>1.e-4,name+" processing");
      MemoryBlock state;fx.getStateInformation(state);float saved=parameter->getValue();
      parameter->setValueNotifyingHost(parameter->getDefaultValue());fx.setStateInformation(state.getData(),int(state.getSize()));
      check(std::abs(parameter->getValue()-saved)<.001f,name+" state recall");
      fx.releaseResources();
    };
    const float a[]={0,2,-60,-60,0,-30,20,1,0};
    const float b[]={9,24,-12,-12,100,-10,900,2,-8};
    const int ids[]={1,0,0,2,3,0,102,101,1};
    for(int i=0;i<kks::RoyalFX::total;++i){
      kks::RoyalFX fx(static_cast<kks::RoyalFX::Kind>(i));
      int id=ids[i];auto* p=id>=100?fx.extra[id-100]:fx.p[id];
      if(i==kks::RoyalFX::dynasty)fx.p[0]->setValueNotifyingHost(fx.p[0]->convertTo0to1(0));
      exercise(fx,p,a[i],b[i],fx.getName());
    }
    for(bool delay:{true,false}){
      kks::SpaceFX fx(delay);
      exercise(fx,fx.params[kks::SpaceFX::Depth],delay?10.f:1.f,delay?75.f:4.f,fx.getName());
    }
    setApplicationReturnValue(failed);quit();
  }
  void initialise(const String &args) override {
    if(args=="--production-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto home=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
      if(File::isAbsolutePath(home)){
        kks::suiteProbe=true;
        auto folder=File(home).getChildFile("ProductionCheck-"+Uuid().toString());
        File(home).getChildFile("ProductionLatest.txt").replaceWithText(folder.getFullPathName());
        setApplicationReturnValue(productionChecks(folder));quit();return;
      }
    }
    if(args.startsWith("--production-worker ")){
      SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
      if(!kks::ProductionWorkerServer::launch(File(args.fromFirstOccurrenceOf("--production-worker ",false,false).unquoted()))){
        setApplicationReturnValue(1);quit();
      }
      return;
    }
    if(args=="--factory-master-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto path=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
      if(File::isAbsolutePath(path)){
        kks::suiteProbe=true;
        setApplicationReturnValue(kks::factoryMasterCheck(File(path)));quit();return;
      }
    }
    if(args=="--mixer-correction-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto path=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
      if(File::isAbsolutePath(path)){
        kks::suiteProbe=true;
        setApplicationReturnValue(kks::mixerCorrectionCheck(File(path)));quit();return;
      }
    }
    globalMenus.followWorkspace=true;
    globalMenus.setColour(KksHd::menuBodyId,KksTheme::workspace(Colour(0xff242630)));
    LookAndFeel::setDefaultLookAndFeel(&globalMenus);
    if(args=="--hd-render-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){auto p=SystemStats::getEnvironmentVariable("KKS_HD_CHECK_DIR","");if(File::isAbsolutePath(p)){setApplicationReturnValue(kks::hdRenderCheck(File(p)));quit();return;}}
    if(args=="--tiara-three-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto path=SystemStats::getEnvironmentVariable("KKS_TIARA_CHECK_DIR","");
      if(File::isAbsolutePath(path)){setApplicationReturnValue(kks::tiaraThreeCheck(File(path)));quit();return;}
    }
    if(args=="--crown-four-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto path=SystemStats::getEnvironmentVariable("KKS_CROWN_FOUR_DIR","");
      if(File::isAbsolutePath(path)){setApplicationReturnValue(kks::crownFourCheck(File(path)));quit();return;}
    }
    if(args=="--crown-target-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto path=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
      if(File::isAbsolutePath(path)){
        setApplicationReturnValue(kks::crownTargetCheck(File(path).getChildFile("Crown-target-check.txt")));quit();return;
      }
    }
    if(args=="--crown-final-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto path=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
      if(File::isAbsolutePath(path)){
        File dir(path);dir.createDirectory();
        setApplicationReturnValue(kks::crownFinalCheck(dir.getChildFile("Crown-final-check.txt")));quit();return;
      }
    }
    if(args=="--crown-functional-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      crownFunctionalCheck();return;
    }
      if(args=="--project-realtime-profile"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
         File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))&&
         File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_RT_PROJECT",""))){
        kks::suiteProbe=true;launch(true);
        Timer::callAfterDelay(1000,[this]{
          projectRealtimeSession=std::make_unique<ProjectRealtimeSession>(window->frame->desk,
            kks::root().getChildFile("ProjectRealtimeProfile.txt"),[this](int result){setApplicationReturnValue(result);quit();});
          projectRealtimeSession->start();
        });return;
      }
      if(args=="--realtime-profile"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;launch(true);
      Timer::callAfterDelay(1000,[this]{
        realtimeSession=std::make_unique<RealtimeSession>(window->frame->desk,
          kks::root().getChildFile("RealtimeProfile.txt"),[this](int result){setApplicationReturnValue(result);quit();});
        realtimeSession->start();
      });return;
    }
    if(args=="--asio-diagnostic"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      launch(true);
      Timer::callAfterDelay(1000,[this]{
        auto& d=window->frame->desk;auto& e=d.engine;
        auto log=kks::root().getChildFile("AsioDiagnostic.txt");
        auto config=parseXML(kks::root().getChildFile("devices.xml"));
        auto setup=e.devices.getAudioDeviceSetup();auto* dev=e.devices.getCurrentAudioDevice();
        String report="Driver "+e.devices.getCurrentAudioDeviceType()+" / "+setup.outputDeviceName+
          " / "+String(setup.sampleRate,0)+" Hz / "+String(setup.bufferSize)+" frames\n";
        bool matched=config&&dev&&setup.outputDeviceName==config->getStringAttribute("audioOutputDeviceName")&&
          e.devices.getCurrentAudioDeviceType()==config->getStringAttribute("deviceType")&&
          std::abs(setup.sampleRate-config->getDoubleAttribute("audioDeviceRate"))<.01&&
          setup.bufferSize==config->getIntAttribute("audioDeviceBufferSize");
        if(!matched){log.replaceWithText(report+"Requested device configuration unavailable; no playback test.\n");setApplicationReturnValue(2);quit();return;}
        report+="Inputs "+dev->getInputChannelNames().joinIntoString(", ")+" / active "+dev->getActiveInputChannels().toString(2)+
          "\nOutputs "+dev->getOutputChannelNames().joinIntoString(", ")+" / active "+dev->getActiveOutputChannels().toString(2)+"\n";
        d.install(false,{});d.insertFx(kks::description(kks::standard("KingKDrums")));
        if(!d.projectLoaded()||d.lane().rack->slots.empty()){log.replaceWithText(report+"KKD unavailable.\n");setApplicationReturnValue(3);quit();return;}
        d.song.bpm=180;d.song.loop=true;d.song.inPoint=0;d.song.outPoint=4*60./180.;
        for(int step:{0,4,8,12})d.beat.toggle(d.beat.active(),36,step);
        d.stamp(d.beat.pattern,0,0);d.setMode(false);d.changed();
        auto probe=std::make_shared<DeviceProbe>(e);
        e.devices.removeAudioCallback(&e);e.devices.addAudioCallback(probe.get());
        e.seek(0);e.play(true);
        Timer::callAfterDelay(6100,[this,probe,log,report]()mutable{
          auto& e=window->frame->desk.engine;e.play(false);
          e.devices.removeAudioCallback(probe.get());e.devices.addAudioCallback(&e);
          report+="Callbacks "+String(probe->callbacks.load())+" frames "+String(probe->frames.load())+
            " deadline overruns "+String(probe->late.load())+" long gaps "+String(probe->gaps.load())+
            " max work ms "+String(1000.*probe->maxWork.load()/probe->ticks,3)+
            " max gap ms "+String(1000.*probe->maxGap.load()/probe->ticks,3)+
            " driver XRUN "+String(e.devices.getCurrentAudioDevice()?e.devices.getCurrentAudioDevice()->getXRunCount():-1)+"\n";
          report+="Master peak by expected beat bucket:";
          for(auto& p:probe->peaks)report+=" "+String(p.load(),4);
          log.replaceWithText(report+"\n");quit();
        });
      });return;
    }
    if(args=="--review-audio-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"
       && File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))) {
      launch(true);
      Timer::callAfterDelay(1500,[this]{
        auto& d=window->frame->desk;
        auto& e=d.engine;
        auto log=kks::root().getChildFile("HardwareAudio.txt");
        auto xml=parseXML(kks::root().getChildFile("devices.xml"));
        auto cfg=e.devices.getAudioDeviceSetup();
        bool ready=d.outputReady()&&e.outputReceived;
        bool matches=xml&&cfg.outputDeviceName==xml->getStringAttribute("audioOutputDeviceName")
          &&std::abs(cfg.sampleRate-xml->getDoubleAttribute("audioDeviceRate"))<.01
          &&cfg.bufferSize==xml->getIntAttribute("audioDeviceBufferSize")
          &&e.devices.getCurrentAudioDeviceType()==xml->getStringAttribute("deviceType");
        log.replaceWithText("Device "+cfg.outputDeviceName+" / "+String(cfg.sampleRate,0)+" / "
          +String(cfg.bufferSize)+" ready "+String(int(ready))+" restored "+String(int(matches))+"\n");
        if(!ready||!matches){setApplicationReturnValue(1);quit();return;}
        d.install(false,{});
        d.insertFx(kks::description(kks::standard("KingKDrums")));
        if(!d.projectLoaded()||d.lane().rack->slots.empty()){
          log.appendText("FAIL insertion\n");setApplicationReturnValue(1);quit();return;
        }
        e.left=0;e.right=0;e.play(false);e.pianoKey(38,true,{},d.chosen);
        Timer::callAfterDelay(350,[this,log]{
          auto& d=window->frame->desk;auto& e=d.engine;
          float stopped=jmax(e.left.load(),e.right.load());
          e.pianoKey(38,false,{},d.chosen);
          d.beat.toggle(d.beat.active(),36,0);d.stamp(d.beat.pattern,0,0);
          e.left=0;e.right=0;e.seek(0);e.play(true);
          Timer::callAfterDelay(350,[this,log,stopped]{
            auto& e=window->frame->desk.engine;
            float running=jmax(e.left.load(),e.right.load());e.play(false);
            log.appendText("Stopped peak "+String(stopped,6)+" playback peak "+String(running,6)
              +" driver XRUN "+String(e.devices.getXRunCount())+"\n");
            setApplicationReturnValue(stopped>.0001f&&running>.0001f?0:1);quit();
          });
        });
      });
      return;
    }
    if(args=="--kkd-io-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"
       && File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))) {
      kks::suiteProbe=true;
      launch(false);
      Timer::callAfterDelay(800,[this]{
        auto& d=window->frame->desk;
        auto log=kks::root().getChildFile("KkdIo.txt");
        log.replaceWithText("");
        auto check=[&](bool ok,String label){log.appendText(String(ok?"PASS ":"FAIL ")+label+"\n");return ok;};
        d.install(false,{});
        d.insertFx(kks::description(kks::standard("KingKDrums")));
        bool ok=check(d.projectLoaded()&&!d.lane().rack->slots.empty(),"clean track KKD insertion");
        if(ok){
          auto& e=d.engine;
          AudioBuffer<float> out(2,512);
          auto pump=[&](int blocks){float peak=0;for(int i=0;i<blocks;++i){
            e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,512,{});
            peak=jmax(peak,out.getMagnitude(0,512));
          }return peak;};
          e.play(false);e.pianoKey(38,true,{},d.chosen);
          ok&=check(pump(12)>.0001f,"stopped audition through master");
          e.pianoKey(38,false,{},d.chosen);
          auto row=d.beat.active();
          d.beat.toggle(row,36,0);d.stamp(d.beat.pattern,0,0);
          e.seek(0);e.play(true);
          ok&=check(pump(12)>.0001f,"Beat Map MIDI through master");
          e.play(false);
          d.beat.toggle(row,36,0);
          d.bank.addNote(row,38,0,.25,110);
          d.changed();e.seek(0);e.play(true);
          ok&=check(pump(12)>.0001f,"Piano Roll MIDI through master");
          e.play(false);
          row.removeChild(row.getChild(row.getNumChildren()-1),nullptr);
          d.bank.addNote(row,49,256./e.sr*e.bpm/60.,.01,120);
          d.changed();
          for (int frames : {192,512}) {
            out.setSize(2,frames);
            auto render = [&]{
              e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,frames,{});
            };
            e.seek(0);
            e.loop=true;
            e.loopIn=0;
            constexpr int boundaryOffset=137;
            e.end=(3*frames+boundaryOffset)/e.sr;
            e.play(true);
            for(int i=0;i<4;++i)render();
            const auto suffix=" at "+String(frames)+" frames";
            ok&=check(out.getMagnitude(0,boundaryOffset-48,48)>.0001f,
                      "crash sounding before loop wrap"+suffix);
            ok&=check(out.getMagnitude(0,boundaryOffset,48)>.0001f,
                      "crash tail after loop wrap before any new note"+suffix);
            e.play(false);
            for(int i=0;i<8;++i)render();
            ok&=check(out.getMagnitude(0,frames)<.00001f,"explicit Stop silences drums"+suffix);
            e.pianoKey(49,true,{},d.chosen);
            for(int i=0;i<3;++i)render();
            ok&=check(out.getMagnitude(0,frames)>.0001f,"live crash after Stop"+suffix);
            e.pending.addEvent(MidiMessage::aftertouchChange(1,49,127),0);
            for(int i=0;i<8;++i)render();
            ok&=check(out.getMagnitude(0,frames)<.00001f,"intentional cymbal choke"+suffix);
            e.pianoKey(49,false,{},d.chosen);
          }
        }
        setApplicationReturnValue(ok?0:1);quit();
      });
      return;
    }
    if(args=="--project-engineering-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      setApplicationReturnValue(checkProjectEngineering()?0:1);quit();return;
    }
    if(args=="--piano-tools-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      setApplicationReturnValue(checkPianoTools()?0:1);quit();return;
    }
    if(args=="--learning-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto folder=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
      if(File::isAbsolutePath(folder)){
        setApplicationReturnValue(kks::StudioGuide::verify(File(folder))?0:1);
        quit();return;
      }
    }
#include "../tests/Phase2.h"
#include "../tests/EngineeringCheck.h"
#include "../tests/ProjectWorkflowCheck.h"
#include "../tests/CompressorCheck.h"
#include "../tests/ProductionMetrics.h"
#include "../tests/StudioReview.h"
#include "../tests/Phase2UI.h"
#include "../tests/PlaylistPass.h"
#include "../tests/RecordingPanel.h"
#include "../tests/DeviceFlow.h"
#include "CrownFlow.h"
#include "../tests/DrumReview.h"
    if(args=="--automation-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
      auto root=File(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""));
      if(!File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){setApplicationReturnValue(1);quit();return;}
      setApplicationReturnValue(kks::automationCheck(root.getChildFile("automation")));quit();return;
    }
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
#include "../tests/HeavyAudioCheck.h"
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
        check(u.beat.displayAssignment(u.beat.active())==0&&u.availableStrip()==4,"new sample unassigned");
        auto vst=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory().getChildFile("VST3/KingKDrums.vst3");
        auto desc=kks::isolate(vst);if(desc.isInstrument)u.insertFx(desc);
        auto ch=u.beat.active();int source=u.number(ch["instrument"].toString())-1;
        check(source>=0&&u.song.lanes[source].hiddenInstrument&&u.beat.displayAssignment(ch)==0,"new KKD unassigned");
        if(source>=0){
          auto rack=u.song.lanes[source].rack;u.song.lanes[source].gain=-3;
          kks::Envelope a;a.rack=rack->id;u.song.envelopes.push_back(a);
          auto effect=std::make_shared<kks::Slot>();
          effect->desc=kks::isolate(vst.getSiblingFile("KingKVox.vst3"));
          if(effect->load(48000))rack->slots.push_back(effect);
          u.ensureStrips(8);auto destination=u.song.lanes[7].rack;
          auto destinationSlots=destination->slots.size();
          u.setAssignment(ch,8);
          check(rack->slots.size()==2&&rack->slots.back()==effect&&destination->slots.size()==destinationSlots,"FX identity");
          check(u.song.lanes[source].rack==rack&&u.song.lanes[source].gain==-3&&
                u.song.lanes[source].bus==destination->id&&u.song.envelopes.back().rack==rack->id,
                "Owned processing feeds new destination without replacing its rack");
          check(u.beat.assignment(ch)==8&&rack->slots.front()->plugin!=nullptr,"live instrument");
        }
        r.groupEdit(50);kks::PatternEditor::Recipe config;config.octaves=2;config.order=3;
        auto notes=r.active();if(!r.group.size()){u.bank.addNote(notes,60,0,1,100);r.groupEdit(50);}
        auto preview=r.generate(r.group,false,config,43);check(preview.size()==r.group.size(),"random preview");
        auto arp=r.generate(r.group,true,config,43);check(arp.size()>=2,"arp");
        u.addFactory(0);check(u.beat.displayAssignment(u.beat.active())==0&&
          u.song.lanes[u.number(u.beat.active()["instrument"].toString())-1].hiddenInstrument,
          "native instrument starts unassigned");
        auto file=folder.getChildFile("Session.kks");u.store(file);u.install(false,file);
        check(u.song.clips.size()==4&&u.song.clips[0].duration==period*2,"session recall");
        check(source>=0&&source<int(u.song.lanes.size())&&u.song.lanes[source].rack->slots.size()==2&&
              u.song.lanes[source].rack->slots.front()->plugin!=nullptr&&
              u.song.lanes[source].bus==u.song.lanes[7].rack->id,"hosted routing recall");
        check(u.recent.size()&&u.recent[0]==file.getFullPathName(),"recent");
        kks::Export ex(u.song,folder.getChildFile("Render"),true,48000,24,period*2);
        ex.startThread();ex.waitForThreadToExit(-1);
        kks::Lane result;result.file=ex.dir.getChildFile("00 Stereo mix.wav");
        check(u.lib.read(result)&&result.data->getMagnitude(0,result.data->getNumSamples())>.0001f&&result.data->getMagnitude(result.data->getNumSamples()/2,result.data->getNumSamples()/2)>.0001f,"WAV both cycles");
        for(int t=0;t<6;t++){u.skin.theme(t);u.setSize(t%2?1360:1920,t%2?768:1080);u.resetLayout();u.refreshPage();check(u.windows[1].getWidth()>u.windows[2].getWidth()&&u.windows[0].getWidth()>u.windows[2].getWidth(),"layout "+String(t));}
        quit();
      });return;
    }
    if(args=="--playlist-hit-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      launch(false);
      Timer::callAfterDelay(1750,[this]{
        auto& u=window->frame->desk;
        auto log=File::getCurrentWorkingDirectory().getChildFile("playlist-hit-check.txt");
        log.replaceWithText("");
        int failed=0;
        auto check=[&](bool ok,String name){if(!ok)++failed;log.appendText((ok?String("OK "):String("FAIL "))+name+"\n");};
        auto mouse=[](Component& c,int x,int y,int dx,int dy){
          auto now=Time::getCurrentTime();
          return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(float(x),float(y)),
            ModifierKeys(ModifierKeys::leftButtonModifier),0,0,0,0,0,&c,&c,now,
            Point<float>(float(x-dx),float(y-dy)),now,1,dx||dy);
        };
        for(auto size:{Point<int>(1360,768),Point<int>(1920,1080),Point<int>(2560,1440)}){
          u.setSize(size.x,size.y);u.resetLayout();u.drawPage();
          auto& win=u.windows[0];win.show();
          for(bool expanded:{false,true,false}){
            if(win.maxim!=expanded)win.maximize();
            auto& body=win.body;u.tool=0;u.origin=0;u.first=0;
            String label=String(size.x)+(expanded?" expanded":" windowed");
            check(u.x1==win.logical()-u.rail,label+" boundary");
            for(int x:{u.x0+12,(u.x0+u.x1)/2,u.x1-12}){
              int y=u.top+12;
              auto p=u.workspace.getLocalPoint(&body,Point<int>(x,y));
              check(u.workspace.getComponentAt(p)==&body,label+" hit "+String(x));
              check(u.modeAt(x,y)==0,label+" cursor "+String(x));
            }
            u.song.clips.clear();
            auto id=u.beat.pattern["id"].toString();double period=u.song.period(id);
            u.song.clips.push_back({id,0,period,0,false});
            u.song.clips.push_back({id,1,period*2,0,false});
            int a=u.x0+8,b=u.x1-12,y=u.top+12,ey=u.top+u.heightOf(0)+12;
            u.arrDown(mouse(body,a,y,0,0));
            check(u.boxing,label+" marquee starts");
            u.arrDrag(mouse(body,b,ey,b-a,ey-y));
            check(u.boxMoved&&u.picks.size()==2&&u.boxEnd.x==b,label+" full width selection");
            u.arrUp(mouse(body,b,ey,b-a,ey-y));
            check(!u.boxing&&u.picks.size()==2,label+" release retains selection");
            if(!expanded){
              auto* edge=win.getComponentAt(win.getWidth()-2,win.getHeight()/2);
              check(dynamic_cast<ResizableBorderComponent*>(edge)!=nullptr,label+" frame resize edge");
            }
            u.song.clips.clear();u.picks.clear();
          }
        }
        setApplicationReturnValue(failed);quit();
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
        for(int i=0;i<280;++i){r.edgeScroll(r.left()+r.cols*r.width(),r.edgeTime+65);r.resizeEnd(r.left()+r.cols*r.width());}
        check(r.steps()>256&&double(r.focus["length"])>64,"extend and scroll");
        r.session.undo.beginNewTransaction();
        for(int i=0;i<280;++i){r.edgeScroll(r.left(),r.edgeTime+65);r.resizeEnd(r.left());}
        r.resizeEnd(r.left()+4*r.width());
        check(double(r.focus["length"])==1,"shorten");
        r.session.undo.undo();check(double(r.focus["length"])>64,"undo");
        r.session.undo.redo();check(double(r.focus["length"])==1,"redo");
        quit();
      });return;
    }
    if(args=="--project-signal-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_RT_PROJECT",""))) {
      kks::suiteProbe=true;launch(false);
      Timer::callAfterDelay(1200,[this]{
        File project(SystemStats::getEnvironmentVariable("KKS_RT_PROJECT",""));
        setApplicationReturnValue(projectSignalCheck(window->frame->desk,project,kks::root()));quit();
      });return;
    }
    if(args=="--guitar-null-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_RT_PROJECT",""))){
      kks::suiteProbe=true;launch(false);
      Timer::callAfterDelay(1200,[this]{
        File project(SystemStats::getEnvironmentVariable("KKS_RT_PROJECT",""));
        setApplicationReturnValue(guitarNullCheck(project,kks::root()));quit();
      });return;
    }
    if(args=="--fx-bypass-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1" &&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;launch(false);
      Timer::callAfterDelay(1200,[this]{
        setApplicationReturnValue(fxBypassCheck(window->frame->desk,kks::root()));quit();
      });return;
    }
    if(args=="--kkd-insertion-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1" &&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;launch(false);
      Timer::callAfterDelay(1200,[this]{
        setApplicationReturnValue(kkdInsertionCheck(window->frame->desk,kks::root()));quit();
      });return;
    }
    if(args=="--workflow-routing-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1" &&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;launch(false);
      Timer::callAfterDelay(1200,[this]{
        auto& u=window->frame->desk;
        auto dir=kks::root();
        auto log=dir.getChildFile("workflow-routing.txt");log.replaceWithText("");
        int failed=0;auto check=[&](bool ok,String text){failed+=!ok;log.appendText(String(ok?"PASS ":"FAIL ")+text+"\n");};
        u.install(false,{});u.ensureStrips(64);
        auto wav=dir.getChildFile("routing-probe.wav");
        {
          auto stream=wav.createOutputStream();
          auto* writer=WavAudioFormat().createWriterFor(stream.get(),48000,2,24,{},0);
          if(!writer){setApplicationReturnValue(1);quit();return;}
          stream.release();std::unique_ptr<AudioFormatWriter> own(writer);
          kks::Buffer b(2,4800);
          for(int ch=0;ch<2;ch++)for(int n=0;n<4800;n++)b.setSample(ch,n,.2f*std::sin(n*.07f));
          own->writeFromAudioSampleBuffer(b,0,4800);
        }
        u.beat.addChannel(File());auto c=u.beat.active();
        c.setProperty("path",wav.getFullPathName(),nullptr);
        u.bank.addNote(c,60,0,.25,110);u.song.clips.clear();u.stamp(u.beat.pattern,0,0);
        for(int channel:{1,22,64}){
          int raw=u.channelAt(channel)-1;
          check(raw>=0&&u.displayChannel(raw+1)==channel,"round-trip FX "+String(channel));
          u.setAssignment(c,raw+1,true);
          check(u.beat.displayAssignment(c)==channel&&c["dest"].toString()==u.song.lanes[raw].rack->id,
                "assignment FX "+String(channel));
          kks::MixGraph graph;graph.build(u.song,u.lib);graph.prepare(48000);
          kks::Buffer out(2,512);graph.render(out,0,48000,120,512,true,-1,nullptr,nullptr,false,raw);
          check(out.getMagnitude(0,512)>.0001f,"audio reaches mixer "+String(channel));
          int other=u.channelAt(channel==1?22:1)-1;
          graph.render(out,0,48000,120,512,true,-1,nullptr,nullptr,false,other);
          check(out.getMagnitude(0,512)<.00001f,"other mixer strip silent "+String(other+1));
        }
        check(u.channelAt(0)==0,"Master remains zero");
        auto first=u.song.lanes[u.channelAt(1)-1].rack->id;
        auto last=u.song.lanes[u.channelAt(64)-1].rack->id;
        u.song.mixerOrder.add(last);u.song.mixerOrder.add(first);
        check(u.channelAt(1)==u.number(last)&&u.displayChannel(u.number(first))==2,
              "reordered strips retain rack identity");
        auto& body=u.windows[0].body;
        auto mouse=[&](bool right){
          auto now=Time::getCurrentTime();int x=u.x0+100,y=u.top+16;
          return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(float(x),float(y)),
            ModifierKeys(right?ModifierKeys::rightButtonModifier:0),0,0,0,0,0,&body,&body,now,
            Point<float>(float(x),float(y)),now,1,false);
        };
        u.arrDown(mouse(true));u.checkRightToolHold(u.rightDownTime+299,true);
        check(u.erasePending&&!u.rightToolHeld,"short right press remains contextual");
        u.checkRightToolHold(u.rightDownTime+301,true);
        check(!u.erasePending&&u.rightToolHeld,"300 ms hold opens tools");
        u.arrUp(mouse(false));check(!u.rightToolHeld&&!u.erasePending,"release consumes hold");
        PopupMenu::dismissAllActiveMenus();
        setApplicationReturnValue(failed);quit();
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
    if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1" &&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","")) &&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_QA_VST3","")))
      kks::suiteProbe=true;
    // One-shot capture of the actual Scepter editor in the running DAW.
    if(args=="--scepter-hotfix-capture"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      launch(false);
      Timer::callAfterDelay(900,[this]{
        auto& d=window->frame->desk;d.install(false,{});
        if(!d.installEffect(-100,kks::RoyalFX::describe(kks::RoyalFX::sceptre))||d.editors.empty()){
          setApplicationReturnValue(5);quit();return;
        }
        d.engine.suspend();
        Timer::callAfterDelay(600,[this]{scepterProbe(0,0,0.0);});
      });return;
    }
    if(args=="--royal39"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;setApplicationReturnValue(kks::royalCheck());quit();return;
    }

    if(args=="--crown-visual-views"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      launch(false);Timer::callAfterDelay(700,[this]{window->frame->desk.install(false,{});royalView39(0);});return;
    }
    if(args=="--crown-interaction"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      int index=jlimit(0,11,SystemStats::getEnvironmentVariable("KKS_CROWN_INDEX","0").getIntValue());
      kks::suiteProbe=true;launch(false);
      Timer::callAfterDelay(700,[this,index]{
        auto& d=window->frame->desk;d.install(false,{});
        auto desc=index==11?kks::description(kks::standard("Crown Compressor")):
          index<9?kks::RoyalFX::describe(index):kks::SpaceFX::describe(index==10);
        if(!d.installEffect(-100,desc)){setApplicationReturnValue(5);quit();return;}
      });return;
    }
    if(args=="--royal39-views"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      launch(false);
      Timer::callAfterDelay(700,[this]{
        auto& d=window->frame->desk;d.install(false,{});
        auto files=d.factoryRoot().getChildFile("Kicks").findChildFiles(File::findFiles,false,"*.wav");
        if(files.isEmpty()){setApplicationReturnValue(2);quit();return;}
        d.beat.addChannel(files[0]);d.showBeatSample(d.beat.active());sampleView39(0);
      });return;
    }
    if(args=="--showcase39"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      launch(false);Timer::callAfterDelay(700,[this]{showcase39(0);});return;
    }
    if(args=="--evidence39"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      launch(false);Timer::callAfterDelay(700,[this]{evidence39(0);});return;
    }
    if((args=="--space206"||args=="--load205"||args=="--analysis205")&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
      kks::suiteProbe=true;int rc=args=="--space206"?kks::space206():kks::load205(args=="--analysis205");if(rc>=0){setApplicationReturnValue(rc);quit();}return;
    }
    if (args == "--suite-host" || args == "--suite-snapshot" || args=="--compressor-snapshot") {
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
      onlyCompressor=args=="--compressor-snapshot";editors(0);
      return;
    }
    if(args.startsWith("--fx-live-check ")){
      File dir(args.fromFirstOccurrenceOf("--fx-live-check ",false,false).trim().unquoted());
      if(!dir.isDirectory()||!dir.getFullPathName().startsWithIgnoreCase("C:\\")){
        setApplicationReturnValue(2);quit();return;
      }
      launch(true);
      Timer::callAfterDelay(1800,[this,dir]{
        if(!window||!window->frame)return;
        auto& e=window->frame->desk.engine;
        const ScopedLock lock(e.devices.getAudioCallbackLock());
        e.liveBypassCapture.start(dir,e.sr);
      });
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
  bool onlyCompressor=false;
  void editors(int i) {
    if(onlyCompressor&&i){shot.reset();quit();return;}
    if (i == ((galleryMode||SystemStats::getEnvironmentVariable("KKS_ACCEPTANCE_VIEWS","")=="1")?5:3)) {
      shot.reset();
      quit();
      return;
    }
    auto name = onlyCompressor?String("Crown Compressor"):StringArray{"KingKVox", "KingKGuitar", "KingKDrums", "CrownGuitar", "CrownBass"}[i];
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
#include "../tests/ProductionChecks.h"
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
  void capture39(Component& component,String name){
    auto image=component.createComponentSnapshot(component.getLocalBounds());
    auto file=File::getCurrentWorkingDirectory().getChildFile("Verification/"+name+".png");
    FileOutputStream out(file);out.setPosition(0);out.truncate();PNGImageFormat().writeImageToStream(image,out);
  }
  // Capture the actual host window for editors containing native child HWNDs.
  // Component snapshots alone omit those child surfaces on Windows.
  // Isolated visual probe. Feed the installed editor's own processor while
  // the test workspace's device engine is suspended.
  void scepterProbe(int stage,int count,double phase){
    auto& d=window->frame->desk;
    if(d.editors.empty()||!d.editors.back()->effect){setApplicationReturnValue(6);quit();return;}
    auto* fx=dynamic_cast<kks::RoyalFX*>(d.editors.back()->effect->plugin.get());
    if(!fx){setApplicationReturnValue(6);quit();return;}
    AudioBuffer<float> b(2,512);MidiBuffer midi;
    for(int i=0;i<512;++i){
      float wave=std::sin(phase);phase+=2*juce::MathConstants<double>::pi*440/44100;
      b.setSample(0,i,wave*(stage==0?0.f:stage==1?.25f:.8f));
      b.setSample(1,i,wave*(stage==0?0.f:stage==1?.65f:.4f));
    }
    fx->processBlock(b,midi);
    if(count<12){Timer::callAfterDelay(30,[this,stage,count,phase]{scepterProbe(stage,count+1,phase);});return;}
    bool ok=captureHosted39(*window,stage==0?"Scepter-Rest":stage==1?"Scepter-Active":"Scepter-Swept");
    if(!ok||stage==2){setApplicationReturnValue(ok?0:6);quit();return;}
    Timer::callAfterDelay(100,[this,stage,phase]{scepterProbe(stage+1,0,phase);});
  }
  bool captureHosted39(Component& component,String name){
    auto* peer=component.getPeer();if(!peer)return false;
    auto hwnd=static_cast<HWND>(peer->getNativeHandle());RECT wr{};
    if(!hwnd||!GetWindowRect(hwnd,&wr))return false;
    int w=wr.right-wr.left,h=wr.bottom-wr.top;if(w<=0||h<=0)return false;
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;
    bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    void* bits=nullptr;HDC dc=CreateCompatibleDC(nullptr);HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!dc||!bmp||!bits){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);return false;}
    auto old=SelectObject(dc,bmp);bool ok=PrintWindow(hwnd,dc,2)!=0;
    if(ok){
      auto origin=component.localPointToGlobal(Point<int>(0,0));
      int x=origin.x-wr.left,y=origin.y-wr.top,cw=component.getWidth(),ch=component.getHeight();
      if(x<0||y<0||x+cw>w||y+ch>h)ok=false;
      else {
        Image im(Image::RGB,cw,ch,true);auto* pixels=static_cast<const uint32*>(bits);
        for(int yy=0;yy<ch;++yy)for(int xx=0;xx<cw;++xx){auto v=pixels[(y+yy)*w+x+xx];
          im.setPixelAt(xx,yy,Colour(uint8(v>>16),uint8(v>>8),uint8(v)));}
        auto base=name.startsWith("Scepter-")
          ?File(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))
          :File::getCurrentWorkingDirectory();
        auto folder=base.getChildFile("Verification");folder.createDirectory();
        auto file=folder.getChildFile(name+".png");
        FileOutputStream out(file);out.setPosition(0);out.truncate();ok=out.openedOk()&&PNGImageFormat().writeImageToStream(im,out);
      }
    }
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);return ok;
  }
  #include "Showcase39.h"
  void evidence39(int stage){
    auto& d=window->frame->desk;
    if(stage==0){
      d.install(false,{});d.resetLayout();d.addFactory(0);
      d.expanded.addIfNotAlreadyThere("Crown Instruments");d.previews.addIfNotAlreadyThere(0);d.tree();d.drawPage();
      snapshot("Browser-expanded");
    }else if(stage==1){
      d.resetLayout();d.openView(3);d.roll.zoomCols=16;d.roll.cols=16;d.drawPage();snapshot("Piano-close");
    }else if(stage==2||stage==3){
      d.roll.zoomCols=stage==2?64:256;d.roll.cols=d.roll.zoomCols;d.roll.fitDenseGrid();d.drawPage();
      snapshot(stage==2?"Piano-intermediate":"Piano-distant");
    }else if(stage==4){
      d.resetLayout();d.openView(0);d.drawPage();d.mixerMenu(0);
      if(auto* c=Component::getCurrentlyModalComponent())capture39(*c,"Mixer-menu");
      PopupMenu::dismissAllActiveMenus();
    }else if(stage==5||stage==6){
      if(stage==5){d.openMixerColour(0);
        if(auto* c=Component::getCurrentlyModalComponent())capture39(*c,"Channel-colour-picker");}
      else {
        CallOutBox* box=dynamic_cast<CallOutBox*>(Component::getCurrentlyModalComponent());auto& desktop=Desktop::getInstance();
        for(int i=0;i<desktop.getNumComponents();++i)if(auto* c=dynamic_cast<CallOutBox*>(desktop.getComponent(i)))box=c;
        if(box){capture39(*box,"Channel-colour-picker");box->dismiss();}
      }
    }else if(stage==7){
      PopupMenu::dismissAllActiveMenus();d.dragging=true;d.draggingAudio=true;
      auto files=d.factoryRoot().getChildFile("Kicks").findChildFiles(File::findFiles,false,"*.wav");
      if(files.isEmpty()){setApplicationReturnValue(7);quit();return;}
      d.picked=files[0];bool found=false;
      for(int y=100;y<d.getHeight()&&!found;y+=4)for(int x=d.getWidth()/2;x<d.getWidth()&&!found;x+=8)
        if(d.audioTarget({x,y})==0){d.badge={x,y};found=true;}
      if(!found){setApplicationReturnValue(8);quit();return;}
      d.drawPage();snapshot("Playlist-drop-target");
      d.dragging=d.draggingAudio=false;
    }else {quit();return;}
    Timer::callAfterDelay(350,[this,stage]{evidence39(stage+1);});
  }
  void sampleView39(int page){
    auto& d=window->frame->desk;
    if(page==3){d.sampleWindow.reset();wrapperView39(0);return;}
    if(!d.sampleWindow){setApplicationReturnValue(3);quit();return;}
    auto* view=d.sampleWindow->view();
    if(!view){setApplicationReturnValue(4);quit();return;}
    auto* shell=dynamic_cast<kks::Desk::SampleShell*>(d.sampleWindow->getContentComponent());
    if(shell&&shell->chrome.pageChanged)shell->chrome.pageChanged(page);
    Timer::callAfterDelay(300,[this,page]{auto& d=window->frame->desk;
      capture39(*d.sampleWindow,"Sample-"+String(page+1));sampleView39(page+1);});
  }
  void wrapperView39(int index){
    auto& d=window->frame->desk;d.closeEditors();
    if(index==2){royalView39(0);return;}
    auto hosted=kks::standard("mda-vst3");
    auto desc=kks::description(kks::standard("KingKVox"));
    if(index==1){VST3PluginFormat fmt;OwnedArray<PluginDescription> types;fmt.findAllTypesForFile(types,hosted.getFullPathName());
      desc={};for(auto* t:types)if(!t->isInstrument&&t->name.containsIgnoreCase("Limiter")){desc=*t;break;}
      if(desc.name.isEmpty())for(auto* t:types)if(!t->isInstrument){desc=*t;break;}}

    if(!d.installEffect(-100,desc)||d.editors.empty()){wrapperView39(index+1);return;}
    Timer::callAfterDelay(400,[this,index]{auto& d=window->frame->desk;auto& w=*d.editors.back();
        if(!captureHosted39(w,index==0?"Wrapper-native":"Wrapper-hosted"))
          capture39(w,index==0?"Wrapper-native":"Wrapper-hosted");
      if(index==0){w.chrome.expanded=true;w.chrome.syncLayout();
          capture39(w,"Wrapper-settings");w.chrome.expanded=false;w.chrome.syncLayout();
          w.chrome.openMenu();Timer::callAfterDelay(300,[this]{
            if(auto* menu=Component::getCurrentlyModalComponent())capture39(*menu,"Wrapper-menu");
            PopupMenu::dismissAllActiveMenus();wrapperView39(1);
          });return;}
        wrapperView39(index+1);
    });
  }
  void royalView39(int index){
    if(SystemStats::getEnvironmentVariable("KKS_CROWN_TARGET_VIEWS","")=="1"){
      if(index>=9){quit();return;}
      if(index!=3&&index!=7&&index!=8){royalView39(index+1);return;}
    }
    if(SystemStats::getEnvironmentVariable("KKS_CROWN_QA_ONLY","")=="1"&&
       (index<3||index==10)){royalView39(index+1);return;}
    auto& d=window->frame->desk;d.closeEditors();
    if(index==12){quit();return;}
    if(!d.installEffect(-100,index==11?kks::description(kks::standard("Crown Compressor")):index<9?kks::RoyalFX::describe(index):kks::SpaceFX::describe(index==10))){
      setApplicationReturnValue(5);quit();return;
    }
    Timer::callAfterDelay(index==9?3000:350,[this,index]{
      String name=index<9?kks::RoyalFX::names[index]:index==9?"Crown Reverb":index==10?"Crown Delay":"Crown Compressor";
      auto& d=window->frame->desk;

        Component* editor=!d.editors.empty()?d.editors.back()->viewer.getViewedComponent():nullptr;
        bool pass=editor!=nullptr;
        if(editor){
          if(auto* ed=dynamic_cast<AudioProcessorEditor*>(editor)){
            if(auto* proc=ed->getAudioProcessor()){
              proc->prepareToPlay(44100,512);
              AudioBuffer<float> audio(2,512);MidiBuffer midi;
              for(int k=0;k<(index==7?320:32);++k){
                for(int c=0;c<2;++c)for(int i=0;i<512;++i)
                  audio.setSample(c,i,.35f*std::sin(float((k*512+i)*6.28318530718*440/44100)));
                proc->processBlock(audio,midi);
              }
              auto check=[&](Slider& slider,RangedAudioParameter* param){
                if(!param||!slider.isVisible()||!slider.isEnabled())return false;
                auto old=slider.getValue();
                slider.setValue(slider.getMinimum()+.73*(slider.getMaximum()-slider.getMinimum()),sendNotificationSync);
                bool ok=std::abs(param->convertFrom0to1(param->getValue())-slider.getValue())<.11;
                slider.setValue(old,sendNotificationSync);return ok;
              };

              if(auto* v=dynamic_cast<kks::RoyalReferenceView*>(editor)){
                int tested=0;pass=true;
                for(int j=0;j<=200;++j)if(v->sliders[j]&&v->sliders[j]->isVisible()&&v->sliders[j]->isEnabled()){
                  pass=check(*v->sliders[j],v->parameter(j))&&pass;++tested;
                }
                pass=pass&&tested>0;
              }
              if(auto* v=dynamic_cast<kks::RoyalView*>(editor)){
                int tested=0;pass=true;
                for(int j=0;j<=v->fx.count;++j){
                  if(!v->knobs[j]->isVisible()||!v->knobs[j]->isEnabled())continue;
                  auto* param=j==v->fx.count?static_cast<RangedAudioParameter*>(v->fx.mix):v->fx.p[j];
                  pass=check(*v->knobs[j],param)&&pass;++tested;
                }
                pass=pass&&tested>0;
              }
              if(auto* v=dynamic_cast<kks::SpaceView*>(editor)){
                pass=true;int tested=0;
                for(int j=0;j<8;++j)if(v->dial[j].isVisible()&&v->dial[j].isEnabled()){
                  pass=check(v->dial[j],v->fx.params[j])&&pass;++tested;
                }
                pass=pass&&tested>0;
              }
            }
          }else if(auto* v=dynamic_cast<kks::CompView*>(editor)){
            kks::CompDSP dsp;AudioBuffer<float> audio(2,512);
            for(int c=0;c<2;++c)for(int i=0;i<512;++i)audio.setSample(c,i,.65f*std::sin(i*.0627f));
            dsp.process(audio,nullptr,512,44100,v->current,false);v->stats=dsp.stats;
            auto old=v->knobs[0].getValue();v->knobs[0].setValue(old+1,sendNotificationSync);
            pass=std::abs(v->current.v[kks::Comp::Threshold]-v->knobs[0].getValue())<.11;
            v->knobs[0].setValue(old,sendNotificationSync);
          }
          if(index==11){
            std::function<kks::CompView*(Component&)> findPanel=[&](Component& c)->kks::CompView*{
              if(auto* p=dynamic_cast<kks::CompView*>(&c))return p;
              for(auto* child:c.getChildren())if(auto* p=findPanel(*child))return p;
              return nullptr;
            };
            auto* panel=findPanel(*editor);pass=panel!=nullptr;
            if(panel){auto& knob=panel->knobs[kks::Comp::Threshold];auto old=knob.getValue();
              knob.setValue(old-1,sendNotificationSync);
              pass=std::abs(panel->current.v[kks::Comp::Threshold]-knob.getValue())<.11;
              knob.setValue(old,sendNotificationSync);}
            else if(auto* ed=dynamic_cast<AudioProcessorEditor*>(editor)){
              if(auto* proc=ed->getAudioProcessor())for(auto* p:proc->getParameters())if(p->getName(64).containsIgnoreCase("threshold")){
                float old=p->getValue();p->setValueNotifyingHost(.37f);pass=std::abs(p->getValue()-.37f)<.02f;
                p->setValueNotifyingHost(old);break;
              }
            }
          }
          if(index==11){
            auto path=SystemStats::getEnvironmentVariable("KKS_CROWN_PREVIEW_DIR","");
            if(pass&&File::isAbsolutePath(path))File(path).getChildFile("CrownCompressorCapture.request").replaceWithText("capture");
            File::getCurrentWorkingDirectory().getChildFile("Verification/Crown-visual-check.txt").appendText(String(pass?"PASS ":"FAIL ")+name+"\n");
            Timer::callAfterDelay(400,[this]{royalView39(12);});return;
          }
          capture39(*editor,"Native-"+name);
          auto previewDir=SystemStats::getEnvironmentVariable("KKS_CROWN_PREVIEW_DIR","");
          if(pass&&File::isAbsolutePath(previewDir)){
            File dir(previewDir);dir.createDirectory();
            String key=index<9?"Royal"+String(index):index==9?"Reverb":index==10?"Delay":"Compressor";
            FileOutputStream out(dir.getChildFile(key+".png"));out.setPosition(0);out.truncate();
            auto image=kks::capturePluginPreview(*editor);
            if(image.isValid())PNGImageFormat().writeImageToStream(image,out);
          }
        }
        File::getCurrentWorkingDirectory().getChildFile("Verification/Crown-visual-check.txt").appendText(
          String(pass?"PASS ":"FAIL ")+name+"\n");
      royalView39(index+1);
    });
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
  void shutdown() override { window.reset(); LookAndFeel::setDefaultLookAndFeel(nullptr); }
  void anotherInstanceStarted(const String &) override {
    if (window)
      window->toFront(true);
  }
};
START_JUCE_APPLICATION(StudioApp)



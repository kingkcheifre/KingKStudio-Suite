#include <juce_audio_utils/juce_audio_utils.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "PluginPreviewCapture.h"
namespace kks {
using namespace juce;
// Capture only an already-open editor. Native child windows are not included in
// JUCE component snapshots, so ask the child to paint into a bitmap on Windows.
Image capturePluginPreview(Component& editor) {
  if(!editor.isShowing() || editor.getWidth()<32 || editor.getHeight()<32) return {};
  #if JUCE_WINDOWS
  HWND child=nullptr;
  auto findChild=[&](auto&& self,Component& c)->void {
    if(child)return;
    if(auto* host=dynamic_cast<HWNDComponent*>(&c))
      child=static_cast<HWND>(host->getHWND());
    for(auto* sub:c.getChildren())self(self,*sub);
  };
  findChild(findChild,editor);
  if(child && IsWindow(child)){
    RECT r{};
    if(!GetWindowRect(child,&r))return {};
    int w=r.right-r.left,h=r.bottom-r.top;
    if(w<32||h<32||w>4096||h>4096)return {};
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    HDC dc=CreateCompatibleDC(nullptr);void* bits=nullptr;
    HBITMAP bmp=dc?CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0):nullptr;
    if(!dc||!bmp||!bits){if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);return {};}
    auto old=SelectObject(dc,bmp);Image image;
    if(PrintWindow(child,dc,2)){
      image=Image(Image::RGB,w,h,false);
      auto* p=static_cast<const uint32*>(bits);
      for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        auto v=p[y*w+x];image.setPixelAt(x,y,Colour(uint8(v>>16),uint8(v>>8),uint8(v)));
      }
    }
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);return image;
  }
  #endif
  return editor.createComponentSnapshot(editor.getLocalBounds());
}
}

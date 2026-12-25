#pragma once
#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define Rectangle WinGdiRectangle
#include <windows.h>
#undef Rectangle
#undef DrawText
#undef near
#undef far
#endif
// Let the host distinguish text entry from transport keys in native VST3 peers.
namespace KksHostedText {
struct Tracker final : private juce::FocusChangeListener {
  juce::Component& owner;
#if JUCE_WINDOWS
  HWND marked=nullptr;
  void clear(){if(marked&&IsWindow(marked))RemovePropW(marked,L"KingKStudio.TextEntry.1");marked=nullptr;}
#endif
  explicit Tracker(juce::Component& c):owner(c){juce::Desktop::getInstance().addFocusChangeListener(this);}
  ~Tracker() override {
    juce::Desktop::getInstance().removeFocusChangeListener(this);
#if JUCE_WINDOWS
    clear();
#endif
  }
  void globalFocusChanged(juce::Component* c) override {
#if JUCE_WINDOWS
    clear();
    if(!c||!(c==&owner||owner.isParentOf(c)))return;
    if(!dynamic_cast<juce::TextEditor*>(c)&&!c->findParentComponentOfClass<juce::TextEditor>())return;
    auto h=static_cast<HWND>(owner.getWindowHandle());
    if(h&&GetPropW(GetAncestor(h,GA_ROOT),L"KingKStudio.KitReturns.1")){
      if(SetPropW(h,L"KingKStudio.TextEntry.1",HANDLE(1)))marked=h;
    }
#else
    juce::ignoreUnused(c);
#endif
  }
};
}

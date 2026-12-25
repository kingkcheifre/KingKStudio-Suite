#pragma once
#include <functional>

// Observes the application's UI thread before a wheel message reaches a control.
struct InsertInput {
  inline static thread_local InsertInput* current=nullptr;
  std::function<void()> clicked;
  std::function<void(void*)> clickedWindow;
  std::function<bool()> transport;
  bool transportSpaceDown=false;
  std::function<bool()> selected;
  std::function<void(int)> step;
  void* hook=nullptr;
  void* keyboardHook=nullptr;
  bool routedSpaceDown=false;
  int remainder=0;
  void start();
  static bool containsWindow(void* parent,void* child);
  static void raiseWindow(void* window);
  ~InsertInput();
  bool wheel(int delta) {
    if(!selected||!selected())return false;
    remainder+=delta;
    while(remainder>=120){remainder-=120;if(step)step(-1);}
    while(remainder<=-120){remainder+=120;if(step)step(1);}
    return true;
  }
};

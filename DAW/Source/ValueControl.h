#pragma once
#include <JuceHeader.h>
#include "KnobPrecision.h"
namespace kks {
using namespace juce;
struct ParameterEntry final: Component {
  TextEditor input;
  Label title,limits;
  TextButton ok{"OK"},cancel{"Cancel"};
  double lo,hi;
  std::function<void(double)> commit;
  static String number(double v){return String(v,6).trimCharactersAtEnd("0").trimCharactersAtEnd(".");}
  static String percent(double db){
    return number(std::round(1000.*Decibels::decibelsToGain(db,-60.))*.1)+"%";
  }
  static String describe(String name,double v,String unit){
    auto u=unit.trim();
    if(name.equalsIgnoreCase("Pan"))return v==0?String("Center"):number(std::abs(v))+"% "+(v<0?"L":"R");
    if(name=="Preview volume")return number(v)+"%  /  "+(v>0?String(20*std::log10(.01*v),1):String("-inf"))+" dB";
    if(u=="dB")return percent(v)+"  /  "+number(v)+" dB";
    if(u=="Hz"&&v>=1000)return number(v/1000)+" kHz";
    if(u=="ms"&&v>=1000)return number(v/1000)+" s";
    return number(v)+unit;
  }
  static bool valid(String s){
    s=s.trim();if(s.startsWithChar('-')||s.startsWithChar('+'))s=s.substring(1);
    return s.containsOnly("0123456789.")&&s.containsAnyOf("0123456789")&&s.indexOfChar('.')==s.lastIndexOfChar('.');
  }
  bool read(double& value){
    auto s=input.getText().trim();
    if(!valid(s))return false;
    value=s.getDoubleValue();return std::isfinite(value)&&value>=lo&&value<=hi;
  }
  void finish(bool accept){
    double v=0;
    if(accept&&!read(v)){input.selectAll();return;}
    if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();
    if(accept){auto fn=commit;fn(v);}
  }
  ParameterEntry(Component& owner,String name,double value,String unit,double a,double b,std::function<void(double)> apply)
    :lo(a),hi(b),commit(std::move(apply)){
    setSize(240,120);
    for(auto* item:std::initializer_list<Component*>{&title,&input,&limits,&ok,&cancel})addAndMakeVisible(item);
    auto accent=owner.findColour(Slider::trackColourId);
    title.setColour(Label::textColourId,accent);
    title.setText(name+"   "+unit.trim(),dontSendNotification);title.setBounds(4,0,232,24);
    input.setBounds(8,26,224,26);input.setText(number(value),false);input.selectAll();
    limits.setBounds(4,54,232,23);limits.setText(number(a)+"  to  "+number(b)+unit,dontSendNotification);
    ok.setBounds(8,84,108,28);cancel.setBounds(124,84,108,28);
    ok.setColour(TextButton::buttonColourId,accent.darker(.6f));
    input.onTextChange=[this]{double v;ok.setEnabled(read(v));};
    input.onReturnKey=ok.onClick=[this]{finish(true);};
    input.onEscapeKey=cancel.onClick=[this]{finish(false);};
  }
  static void open(Component& c,String name,double v,String unit,double a,double b,std::function<void(double)> fn){
    auto content=std::make_unique<ParameterEntry>(c,name,v,unit,a,b,std::move(fn));
    auto* editor=&content->input;
    CallOutBox::launchAsynchronously(std::move(content),Rectangle<int>(1,1).withPosition(Desktop::getMousePosition()),nullptr);
    editor->grabKeyboardFocus();editor->selectAll();
  }
};
struct LiveValue {
  std::unique_ptr<Label> tip;
  void show(Component& c,const MouseEvent& e,String text){
    auto* root=c.getTopLevelComponent();
    if(!tip){
      tip=std::make_unique<Label>();tip->setInterceptsMouseClicks(false,false);
      tip->setColour(Label::backgroundColourId,Colour(0xff14171c));
      tip->setColour(Label::textColourId,Colours::white);
      tip->setColour(Label::outlineColourId,c.findColour(Slider::trackColourId));
      tip->setJustificationType(Justification::centred);
      root->addAndMakeVisible(*tip);
    }
    tip->setText(text,dontSendNotification);
    auto pt=root->getLocalPoint(nullptr,e.getScreenPosition());
    auto area=root->getLocalBounds();
    if(auto* display=Desktop::getInstance().getDisplays().getDisplayForPoint(e.getScreenPosition()))
      area=area.getIntersection(root->getLocalArea(nullptr,display->userArea));
    Rectangle<int> box(pt.x+18,pt.y-38,jmin(240,area.getWidth()),26);
    if(box.getRight()>area.getRight())box.setX(pt.x-box.getWidth()-18);
    if(box.getY()<area.getY())box.setY(pt.y+17);
    if(dynamic_cast<Slider*>(&c)){
      auto control=root->getLocalArea(&c,c.getLocalBounds());
      if(box.intersects(control)){
        if(control.getRight()+box.getWidth()+6<area.getRight())box.setX(control.getRight()+6);
        else if(control.getX()-box.getWidth()-6>=area.getX())box.setX(control.getX()-6-box.getWidth());
        else box.setY(control.getY()-32>=area.getY()?control.getY()-32:control.getBottom()+6);
      }
    }
    tip->setBounds(box.constrainedWithin(area));tip->toFront(false);
  }
};
struct ValueControl:Slider {
  LiveValue live;
  bool ignored=false,firstClick=false;
  double beforeClick=0;
  String unit;
  void parameter(String name,String suffix){setName(name);unit=suffix;}
  void showValue(const MouseEvent& e){
    live.show(*this,e,getName()+"   "+ParameterEntry::describe(getName(),getValue(),unit));
  }
  void mouseDown(const MouseEvent& e)override{
    ignored=true;
    if(e.mods.isMiddleButtonDown()){
      if(isDoubleClickReturnEnabled())setValue(getDoubleClickReturnValue(),sendNotificationSync);
      return;
    }
    if(e.mods.isLeftButtonDown()&&e.getNumberOfClicks()==2){
      if(firstClick&&(isVertical()||isHorizontal()))setValue(beforeClick,sendNotificationSync);
      firstClick=false;
      ParameterEntry::open(*this,getName(),getValue(),unit,getMinimum(),getMaximum(),
        [s=SafePointer<ValueControl>(this)](double v){if(s&&s->isEnabled())s->setValue(v,sendNotificationSync);});
      return;
    }
    firstClick=e.mods.isLeftButtonDown();beforeClick=getValue();
    ignored=false;Slider::mouseDown(e);if(e.mods.isLeftButtonDown())showValue(e);
  }
  void mouseDoubleClick(const MouseEvent&)override{}
  void mouseDrag(const MouseEvent& e)override{if(!ignored){if(e.mouseWasDraggedSinceMouseDown())firstClick=false;Slider::mouseDrag(e);showValue(e);}}
  void mouseUp(const MouseEvent& e)override{live.tip.reset();if(!ignored)Slider::mouseUp(e);ignored=false;}
};
}

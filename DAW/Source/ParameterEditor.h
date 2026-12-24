// Theme-compatible fallback for processors without their own editor.
struct ParameterEditor final : AudioProcessorEditor, private Timer {
  struct Row final : Component {
    AudioProcessorParameter& parameter;
    Label title,unit;
    Slider slider;
    ToggleButton toggle;
    ComboBox choices;
    enum Kind { continuous, switcher, selector } kind=continuous;
    bool gesture=false;
    explicit Row(AudioProcessorParameter& p):parameter(p){
      title.setText(p.getName(80),dontSendNotification);addAndMakeVisible(title);
      unit.setText(p.getLabel(),dontSendNotification);addAndMakeVisible(unit);
      auto strings=p.getAllValueStrings();
      if(p.isBoolean()){kind=switcher;addAndMakeVisible(toggle);
        toggle.setButtonText("Enabled");toggle.onClick=[this]{set(toggle.getToggleState()?1.f:0.f);};}
      else if(p.isDiscrete()&&strings.size()>1&&strings.size()<=256){
        kind=selector;addAndMakeVisible(choices);
        choices.addItemList(strings,1);
        choices.onChange=[this]{if(choices.getSelectedItemIndex()>=0)
          set(float(choices.getSelectedItemIndex())/float(choices.getNumItems()-1));};
      }else{
        addAndMakeVisible(slider);slider.setSliderStyle(Slider::LinearHorizontal);
        slider.setTextBoxStyle(Slider::TextBoxRight,false,116,26);
        int steps=p.getNumSteps();
        slider.setRange(0,1,p.isDiscrete()&&steps>1&&steps<100000?1./(steps-1):0);
        slider.setDoubleClickReturnValue(true,p.getDefaultValue());
        slider.textFromValueFunction=[this](double v){return parameter.getText(float(v),64);};
        slider.valueFromTextFunction=[this](const String& v){return double(parameter.getValueForText(v));};
        slider.onDragStart=[this]{gesture=true;parameter.beginChangeGesture();};
        slider.onDragEnd=[this]{if(gesture){parameter.endChangeGesture();gesture=false;}};
        slider.onValueChange=[this]{float v=float(slider.getValue());
          if(gesture)parameter.setValueNotifyingHost(v);else set(v);};
      }
      sync();
    }
    ~Row()override{if(gesture)parameter.endChangeGesture();}
    void set(float v){parameter.beginChangeGesture();parameter.setValueNotifyingHost(jlimit(0.f,1.f,v));parameter.endChangeGesture();}
    void sync(){
      float v=parameter.getValue();
      if(kind==switcher)toggle.setToggleState(v>=.5f,dontSendNotification);
      else if(kind==selector)choices.setSelectedItemIndex(roundToInt(v*(choices.getNumItems()-1)),dontSendNotification);
      else if(!gesture&&!slider.isMouseButtonDown()&&!slider.hasKeyboardFocus(true))
        slider.setValue(v,dontSendNotification);
    }
    void resized()override{
      auto r=getLocalBounds().reduced(10,5);
      auto left=r.removeFromLeft(jmin(250,getWidth()/3));
      title.setBounds(left.removeFromTop(26));unit.setBounds(left);
      r.removeFromLeft(10);
      if(kind==switcher)toggle.setBounds(r);
      else if(kind==selector)choices.setBounds(r.reduced(0,8));
      else slider.setBounds(r);
    }
    void paint(Graphics& g)override{
      g.setColour(Colours::white.withAlpha(.06f));g.drawHorizontalLine(getHeight()-1,8,float(getWidth()-8));
    }
  };
  Component content;
  Viewport viewport;
  OwnedArray<Row> rows;
  explicit ParameterEditor(AudioProcessor& p):AudioProcessorEditor(p){
    for(auto* param:p.getParameters())if(param&&!param->isMetaParameter()){
      auto* row=rows.add(new Row(*param));content.addAndMakeVisible(row);
    }
    viewport.setViewedComponent(&content,false);viewport.setScrollBarsShown(true,false);
    addAndMakeVisible(viewport);setResizable(true,true);setResizeLimits(520,300,1600,1200);
    setSize(780,540);startTimerHz(20);
  }
  ~ParameterEditor()override{stopTimer();viewport.setViewedComponent(nullptr,false);}
  void timerCallback()override{for(auto* row:rows)row->sync();}
  void resized()override{
    viewport.setBounds(getLocalBounds().reduced(8));
    int width=jmax(100,viewport.getWidth()-viewport.getScrollBarThickness()-2);
    content.setSize(width,jmax(1,rows.size()*58));
    for(int i=0;i<rows.size();++i)rows[i]->setBounds(0,i*58,width,58);
  }
};

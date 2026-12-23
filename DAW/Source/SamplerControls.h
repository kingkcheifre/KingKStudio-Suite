#pragma once
// Native sampler page, laid out in file/content/playback and stretch/effects columns.
struct SamplerDot : ToggleButton {
  using ToggleButton::ToggleButton;
  void paintButton(Graphics& g,bool over,bool down) override {
    auto r=getLocalBounds().toFloat();
    float y=r.getCentreY();
    g.setColour(KksTheme::workspace(Suite::steel).brighter(over||down?.3f:0.f));
    g.fillEllipse(2,y-8,16,16);
    g.setColour(KksTheme::workspace(Suite::well));g.fillEllipse(3,y-7,14,14);
    if(getToggleState()){
      g.setColour(skinColour());g.fillEllipse(5,y-5,10,10);
    }
    g.setColour(isEnabled()?KksTheme::workspace(Suite::white):KksTheme::workspace(Suite::muted));
    g.setFont(FontOptions(13.f));
    g.drawText(getButtonText(),23,0,getWidth()-23,getHeight(),Justification::centredLeft);
  }
  Colour skinColour() const {return findColour(ToggleButton::tickColourId, true).isTransparent()?Colour(0xffe0b85e):findColour(ToggleButton::tickColourId,true);}
};
SamplerDot toggles[6],loopButton{"Use loop points"},pingButton{"Ping pong loop"};
ValueControl extra[3];
const StringArray extraKeys{"sampleMultiplier","sampleCrossfade","sampleTrim"};
const StringArray toggleKeys{"sampleDC","sampleInvert","sampleStereoFade","sampleSwap","sampleNormal","sampleReverse"};
const StringArray toggleNames{"Remove DC offset","Reverse polarity","Fade stereo","Swap stereo","Normalize","Reverse"};
TextButton browse{"Browse..."};
std::unique_ptr<FileChooser> sampleChooser;
Audio waveformData;double waveZoom=1,waveOffset=0;
void initSampler(){
  addAndMakeVisible(browse);
  browse.onClick=[this]{
    sampleChooser=std::make_unique<FileChooser>("Replace sample",source.file,"*.wav;*.aiff;*.flac;*.ogg;*.mp3");
    sampleChooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
      [w=SafePointer<BeatSampleView>(this)](const FileChooser& f){
        if(!w)return;auto file=f.getResult();Lane l;l.file=file;
        if(!file.existsAsFile()||!w->d.lib.read(l))return;
        w->d.remember();w->channel.setProperty("path",file.getFullPathName(),nullptr);
        w->channel.setProperty("name",file.getFileNameWithoutExtension(),nullptr);
        w->source=std::move(l);w->pull();w->d.changed();w->repaint();
      });
  };
  for(int i=0;i<6;i++){
    auto& b=toggles[i];addAndMakeVisible(b);b.setButtonText(toggleNames[i]);
    b.onClick=[this,i]{toggle(toggleKeys[i]);};
  }
  for(auto* b:{&loopButton,&pingButton})addAndMakeVisible(b);
  loopButton.onClick=[this]{toggle("sampleLoop");};
  pingButton.onClick=[this]{toggle("samplePingPong");};
  knobs[6].setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  for(int i=0;i<3;i++){
    auto& k=extra[i];addAndMakeVisible(k);k.parameter(i==0?"Multiplier":i==1?"Crossfade":"Trim",i==0?" x":i==1?" s":" %");
    k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(Slider::TextBoxBelow,false,72,18);
    k.setRange(i==0?.25:0,i==0?4:i==1?.1:100,i==1?.001:.01);
    k.setMouseDragSensitivity(i==1?700:600);
    k.onDragStart=[this]{d.remember();editing=true;};
    k.onValueChange=[this,i]{
      if(!editing)d.remember();
      channel.setProperty("sampleEdited",true,nullptr);
      channel.setProperty(extraKeys[i],extra[i].getValue(),nullptr);
      if(!editing)d.changed();
    };
    k.onDragEnd=[this]{editing=false;d.changed();};
  }
}
void pullSampler(){
  Lane processed=source;applyBeatSample(channel,processed);waveformData=processed.data;
  for(int i=0;i<6;i++)toggles[i].setToggleState(bool(channel.getProperty(toggleKeys[i],false)),dontSendNotification);
  loopButton.setToggleState(bool(channel.getProperty("sampleLoop",false)),dontSendNotification);
  pingButton.setToggleState(bool(channel.getProperty("samplePingPong",false)),dontSendNotification);
  for(int i=0;i<3;i++)extra[i].setValue(double(channel.getProperty(extraKeys[i],i==0?1.:0.)),dontSendNotification);
}
Rectangle<int> samplerWave()const{return {12, getHeight()-jmax(100,getHeight()/4)-8,getWidth()-24,jmax(100,getHeight()/4)};}
void layoutSampler(){
  int w=getWidth(),h=getHeight(),split=w/2, bottom=samplerWave().getY()-8;
  for(int i=0;i<16;i++)knobs[i].setVisible(false);
  for(auto* b:{&reverse,&normal,&preview,&reset,&env,&filter,&rootMode})b->setVisible(false);
  filterType.setVisible(false);lfoTarget.setVisible(false);
  declick.setVisible(true);stretchMode.setVisible(true);browse.setVisible(true);
  for(auto& b:toggles)b.setVisible(true);
  loopButton.setVisible(true);pingButton.setVisible(true);
  for(auto& k:extra)k.setVisible(true);
  auto knob=[&](ValueControl& k,int x,int y,int width,int height){k.setVisible(true);k.setBounds(x,y,width,height);};
  browse.setBounds(split-94,18,78,26);
  declick.setBounds(24,151,split-42,25);
  knob(knobs[0],24,bottom-91,72,71);
  loopButton.setBounds(105,bottom-92,split-118,23);
  pingButton.setBounds(105,bottom-66,split-118,23);
  stretchMode.setBounds(w-142,36,126,25);
  int right=split+12, rw=w-right-12, kw=jmin(74,(rw-8)/4);
  knob(knobs[3],right,40,kw,65);knob(extra[0],right+kw,40,kw,65);
  knob(knobs[6],right+2*kw,40,kw,65);
  for(int i=0;i<6;i++)toggles[i].setBounds(right+(i/3)*(rw/2),139+(i%3)*24,rw/2-3,23);
  int ky=bottom-66,cell=rw/5;
  knob(knobs[1],right,ky,cell-2,62);knob(knobs[4],right+cell,ky,cell-2,62);
  knob(knobs[5],right+2*cell,ky,cell-2,62);knob(extra[1],right+3*cell,ky,cell-2,62);
  knob(extra[2],right+4*cell,ky,cell-2,62);
  preview.setVisible(true);reset.setVisible(true);
  preview.setBounds(20,samplerWave().getY()+4,76,22);reset.setBounds(100,samplerWave().getY()+4,62,22);
}
void paintSampler(Graphics& g){
  int w=getWidth(),split=w/2,bottom=samplerWave().getY()-8;
  auto panel=[&](Rectangle<int> r){
    g.setColour(KksTheme::workspace(Suite::well));g.fillRoundedRectangle(r.toFloat(),5);
    g.setColour(KksTheme::workspace(Suite::steel));g.drawRoundedRectangle(r.toFloat().reduced(.5f),5,1);
  };
  panel({12,8,split-18,44});panel({12,58,split-18,127});panel({12,191,split-18,bottom-191});
  panel({split+4,8,split-16,98});panel({split+4,112,split-16,bottom-112});
  g.setFont(skin.font(14,true));g.setColour(KksTheme::workspace(Suite::white));
  auto label=[&](String t,int x,int y,int width){g.drawText(t,x,y,width,20,Justification::centredLeft);};
  label("File",22,12,40);g.setColour(KksTheme::workspace(Suite::muted));
  label(source.file.getFileName(),62,12,split-160);
  g.setColour(skin.accent);label("Content",22,61,120);label("Playback",22,194,120);
  label("Time stretching",split+15,10,160);label("Precomputed effects",split+15,112,180);
  g.setColour(KksTheme::workspace(Suite::muted));label("Loaded in memory",24,84,split-40);
  label("Declicking mode",24,123,140);
  label("Start offset",24,bottom-113,90);
  int right=split+12,rw=w-right-12,kw=jmin(74,(rw-8)/4);
  for(int i=0;i<3;i++)label(StringArray{"Pitch","Multiplier","Time"}[i],right+i*kw,24,kw);
  label("Mode",w-142,14,100);
  int cell=rw/5;
  for(int i=0;i<5;i++)label(StringArray{"Length","In","Out","Crossfade","Trim"}[i],right+i*cell,bottom-85,cell);
  auto r=samplerWave();panel(r);auto inner=r.reduced(8,8);inner.removeFromTop(20);
  g.setColour(skin.accent);
  if(waveformData&&waveformData->getNumSamples()>0){
    int total=waveformData->getNumSamples();bool reverse=bool(channel.getProperty("sampleReverse",false));
    double span=double(total)/waveZoom,begin=waveOffset*total;
    for(int x=0;x<inner.getWidth();x++){
      int a=jlimit(0,total-1,int(begin+span*x/inner.getWidth()));
      int b=jlimit(a+1,total,int(begin+span*(x+1)/inner.getWidth()));
      if(reverse){int t=total-b;b=total-a;a=t;}
      float peak=waveformData->getMagnitude(a,b-a)*inner.getHeight()*.46f;
      g.drawVerticalLine(inner.getX()+x,inner.getCentreY()-peak,inner.getCentreY()+peak);
    }
  }
  double dur=jmax(.001,source.duration());
  for(int i:{0,1}){double v=knobs[i].getValue();if(i==1&&v<=0)v=dur;
    int x=inner.getX()+int((v/dur-waveOffset)*waveZoom*inner.getWidth());
    if(x<inner.getX()||x>inner.getRight())continue;
    g.drawVerticalLine(x,inner.getY(),inner.getBottom());
  }
}

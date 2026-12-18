if(args=="--phase2-ui"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"
   && File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  auto log=kks::root().getChildFile("Phase2UI.txt");log.replaceWithText("");
  auto stage=std::make_shared<int>(0);auto attempts=std::make_shared<int>(0);
  auto next=std::make_shared<std::function<void()>>();
  *next=[this,log,stage,attempts,next]{
    auto& u=window->frame->desk;auto& e=u.engine;auto& s=u.song;
    auto modal=dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent());
    auto finish=[&](int code){setApplicationReturnValue(code);quit();};
    auto wait=[&]{Timer::callAfterDelay(220,*next);};
    auto fail=[&]{log.appendText("FAIL step "+String(*stage)+" "+u.message+"\n");finish(1);};
    if(u.job){wait();return;}
    if(++*attempts>75){fail();return;}
    auto press=[&](String title,String button){
      if(u.studio&&u.studio->isVisible()&&u.studio->getName()==title){
        int command=StringArray{"Analyze","Before","After","Selected","Apply","Revert"}.indexOf(button);
        if(command<0)return false;u.studio->action(command);return true;
      }
      if(!modal||modal->getName()!=title){if(modal)log.appendText(modal->getName()+"\n");return false;}
      modal->triggerButtonClick(button);return true;
    };
    bool ok=true;
    switch(*stage){
    case 0:{
      u.install(false,{});u.setMode(false);s.guard.enabled=false;s.master=0;s.lanes.clear();
      auto& l=s.lanes.emplace_back();l.name="Vocal";l.rate=48000;l.data=std::make_shared<AudioBuffer<float>>(2,96000);
      for(int c=0;c<2;c++)for(int i=0;i<96000;i++)l.data->setSample(c,i,float(.08*std::sin(2.*MathConstants<double>::pi*i/48.)));
      u.chosen=0;u.sync();u.changed();u.engineer();
      AudioBuffer<float> in(2,480),out(2,480);in.clear();
      for(int i=0;i<70;i++)e.audioDeviceIOCallbackWithContext(in.getArrayOfReadPointers(),2,out.getArrayOfWritePointers(),2,480,{});
      break;
    }
    case 1:ok=press("Crown Engineer","Analyze");break;
    case 2:ok=s.lanes[0].gain==0&&e.graph.channels[0]->lane.gain!=0&&press("Crown Engineer","Before");break;
    case 3:ok=e.graph.channels[0]->lane.gain==0&&press("Crown Engineer","After");break;
    case 4:ok=press("Crown Engineer","Revert");break;
    case 5:ok=e.graph.channels[0]->lane.gain==0;u.masterOptions({});break;
    case 6:ok=press("Crown Master","Analyze");break;
    case 7:if(u.job){wait();return;}ok=!s.guard.enabled&&e.guardConfig.enabled&&e.compareLevel<1&&press("Crown Master","Before");break;
    case 8:ok=!e.guardConfig.enabled&&press("Crown Master","After");break;
    case 9:ok=press("Crown Master","Apply");break;
    case 10:{
      ok=s.guard.enabled&&e.compareLevel==1;auto& r=u.roll;auto c=r.active();
      c.removeAllChildren(nullptr);u.bank.addNote(c,60,0,1,80);r.group.clear();r.group.add(c.getChild(0));r.expression(true);break;
    }
    case 11:if(modal&&modal->getTextEditor("to"))modal->getTextEditor("to")->setText("67");ok=press("Slide notes","Apply");break;
    case 12:ok=int(u.roll.active().getChild(0)["delta"])==7;u.roll.groupEdit(57);break;
    case 13:ok=press("Arpeggiator","Preview");break;
    case 14:ok=u.roll.previewNotes.size()>1&&press("Preview","Cancel");break;
    case 15:ok=u.roll.active().getNumChildren()==1&&u.roll.previewNotes.isEmpty();u.roll.groupEdit(58);break;
    case 16:ok=press("Randomize notes","Preview");break;
    case 17:ok=press("Preview","Apply");break;
    case 18:ok=u.roll.active().getNumChildren()==1&&u.roll.previewNotes.isEmpty();break;
    default:finish(0);return;
    }
    if(!ok){fail();return;}
    log.appendText("PASS step "+String((*stage)++)+"\n");wait();
  };
  Timer::callAfterDelay(1100,*next);return;
}

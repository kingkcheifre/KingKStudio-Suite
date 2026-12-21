  // Preview-only captures of the real application with an isolated demo session.
  void showcase39(int stage){
    auto& d=window->frame->desk;
    auto modal=[this](String name){
      if(auto* c=Component::getCurrentlyModalComponent()){capture39(*c,name);return;}
      auto find=[&](auto&& self,Component* c)->Component*{
        if(c->getName()=="menu"||dynamic_cast<CallOutBox*>(c))return c;
        for(auto* child:c->getChildren())if(auto* hit=self(self,child))return hit;
        return nullptr;
      };
      auto& desktop=Desktop::getInstance();
      for(int i=0;i<desktop.getNumComponents();++i)if(auto* c=find(find,desktop.getComponent(i))){capture39(*c,name);return;}
      if(window)if(auto* c=find(find,window.get()))capture39(*c,name);
    };
    if(stage==0){
      d.install(false,{});d.resetLayout();
      for(int p:{0,1,22}){d.addFactory(p);auto c=d.beat.active();
        for(int k=0;k<4;++k)d.bank.addNote(c,48+(p==1?4:p==22?-12:0)+k%3*2,k*.75,.5,95-k*7);}
      d.closeEditors();
      d.resetLayout();d.stamp(d.beat.pattern,0,0);d.setMode(false);d.drawPage();
      snapshot("Workspace");
    }else if(stage>=1&&stage<=3){
      d.skin.theme(stage);d.sendLookAndFeelChange();d.repaint();snapshot("Theme-"+String(stage));
    }else if(stage==4){
      d.skin.theme(0);d.sendLookAndFeelChange();d.resetLayout();d.openView(3);d.drawPage();
      snapshot("Piano-Roll");d.roll.showTools();
    }else if(stage==5){
      modal("Piano-Tools");PopupMenu::dismissAllActiveMenus();
      auto panel=std::make_unique<kks::PatternEditor::ToolPanel>(d.roll,kks::PianoToolSettings::quantize);
      CallOutBox::launchAsynchronously(std::move(panel),d.roll.toolsButton.getScreenBounds(),nullptr);
    }else if(stage==6){
      modal("Quantize-Preview");if(auto* c=Component::getCurrentlyModalComponent())if(auto* box=dynamic_cast<CallOutBox*>(c))box->dismiss();
      d.openView(0);d.playlistEngineeringMenu();
    }else if(stage==7){
      modal("Playlist-Tools");PopupMenu::dismissAllActiveMenus();d.openView(3);d.roll.snapButton.triggerClick();
    }else if(stage==8){
      modal("Piano-Snap");PopupMenu::dismissAllActiveMenus();d.openView(0);
      auto files=d.factoryRoot().getChildFile("Kicks").findChildFiles(File::findFiles,false,"*.wav");
      if(!files.isEmpty())d.addFile(files[0],false,0);
      if(!d.song.lanes.empty())d.audioDropdown(int(d.song.lanes.size())-1);
    }else if(stage==9){
      modal("Project-Audio-Unique");PopupMenu::dismissAllActiveMenus();d.mixerMenu(0);
    }else if(stage==10){
      modal("Mixer-Context");PopupMenu::dismissAllActiveMenus();d.openMixerColour(0);
    }else if(stage==11){
      modal("Channel-Colour");if(auto* c=Component::getCurrentlyModalComponent())if(auto* box=dynamic_cast<CallOutBox*>(c))box->dismiss();
      d.showStudioGuide(true);
    }else if(stage>=12&&stage<=15){
      if(d.learningGuide)capture39(*d.learningGuide->getContentComponent(),StringArray{"Learning-Center","Learning-Mixer","Learning-Panning","Learning-Wrapper"}[stage-12]);
      if(d.learningGuide&&stage<15)d.learningGuide->openLesson(StringArray{"What are channel inserts?","Left, center and right placement","Universal plugin wrapper"}[stage-12]);
      if(stage==15){if(d.learningGuide)d.learningGuide->setVisible(false);d.showStudioGuide(false);}
    }else if(stage==16){
      if(d.studioGuide)capture39(*d.studioGuide->getContentComponent(),"Expand-Your-Studio");
      if(d.studioGuide)d.studioGuide->setVisible(false);
      d.openStudio(false);
    }else if(stage==17){
      if(d.studio){capture39(*d.studio,"Crown-Engineer");d.studio->run(true);}
    }else if(stage==18){
      if(d.studio&&d.studio->work){Timer::callAfterDelay(500,[this]{showcase39(18);});return;}
      if(d.studio){capture39(*d.studio,"Crown-Engineer-Review");if(d.studio->ready)d.studio->action(4);}
    }else if(stage==19){
      if(d.studio&&d.studio->work){Timer::callAfterDelay(500,[this]{showcase39(19);});return;}
      if(d.studio)capture39(*d.studio,"Crown-Engineer-Approved");
      if(d.song.suite.engineerApproved){d.closeAssistants();d.openStudio(true);}
    }else if(stage==20){
      if(d.studio&&d.studio->master()){capture39(*d.studio,"Crown-Master");d.studio->run(true);}
    }else if(stage==21){
      if(d.studio&&d.studio->work){Timer::callAfterDelay(500,[this]{showcase39(21);});return;}
      if(d.studio&&d.studio->master())capture39(*d.studio,"Crown-Master-Preview");
      d.closeAssistants();quit();return;
    }
    Timer::callAfterDelay(450,[this,stage]{showcase39(stage+1);});
  }

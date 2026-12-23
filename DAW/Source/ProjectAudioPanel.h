#pragma once
// The rack renders these references with its normal row geometry. No channels
// or clips are created when switching views.
bool projectAudioMode=false;
struct ProjectAudioRef { ValueTree channel; int lane=-1; };
std::vector<ProjectAudioRef> projectSources;
std::vector<ProjectAudioRef> collectProjectAudio(){
  std::vector<ProjectAudioRef> result;StringArray paths;
  for(auto pattern:song.patterns)
    for(auto c:pattern.getChildWithName("Channels")){
      String path=c["path"].toString();
      if(path.isEmpty()||paths.contains(path))continue;
      paths.add(path);result.push_back({c,-1});
    }
  for(int i:projectAudioAssets(song.lanes)){
    auto& l=song.lanes[i];String path=l.file.getFullPathName();
    if(l.sampleOwner.isEmpty()&&path.isNotEmpty()&&paths.contains(path))continue;
    if(path.isNotEmpty())paths.add(path);
    result.push_back({{},i});
  }
  return result;
}
void refreshProjectSources(){
  projectSources=collectProjectAudio();
  if(projectAudioMode){
    beat.row0=jlimit(0,jmax(0,int(projectSources.size())-beat.rows()),beat.row0);
    beat.selected=jlimit(0,jmax(0,int(projectSources.size())-1),beat.selected);
  }
}
void bindProjectAudio(){
  beat.projectCount=[this]{return int(projectSources.size());};
  beat.projectRow=[this](int row){
    PatternEditor::AudioRow out;if(!isPositiveAndBelow(row,int(projectSources.size())))return out;
    auto ref=projectSources[row];
    if(ref.channel.isValid()){
      auto c=ref.channel;out.name=c["name"].toString();out.path=c["path"].toString();
      out.volume=float(c.getProperty("volume",1.));out.pan=float(c.getProperty("pan",0.));
      out.mute=bool(c["mute"]);out.solo=bool(c["solo"]);out.fx=beat.displayAssignment(c);return out;
    }
    if(!isPositiveAndBelow(ref.lane,int(song.lanes.size())))return out;
    auto& l=song.lanes[ref.lane];out.name=l.name;out.path=l.file.getFullPathName();
    out.volume=Decibels::decibelsToGain(l.gain);out.pan=l.pan;
    out.mute=l.mute;out.solo=l.solo;
    int bus=number(l.bus);out.fx=bus>0?displayChannel(bus):0;return out;
  };
  beat.projectAction=[this](int row,int op,double value){
    if(!isPositiveAndBelow(row,int(projectSources.size())))return;
    auto ref=projectSources[row];
    if(ref.channel.isValid()){
      auto c=ref.channel;
      if(op==0){remember();return;}
      if(op==1||op==2){c.setProperty(op==1?"volume":"pan",value,nullptr);return;}
      if(op==7){changed();return;}
      if(op==6){showBeatSample(c);return;}
      if(op==8){channelAction(c,1);return;}
      if(op==5){if(beat.route)beat.route(c);return;}
      if(op==3||op==4){remember();auto key=op==3?"mute":"solo";c.setProperty(key,!bool(c[key]),nullptr);changed();}
      return;
    }
    if(!isPositiveAndBelow(ref.lane,int(song.lanes.size())))return;
    auto& l=song.lanes[ref.lane];
    if(op==0){remember();return;}
    if(op==1){l.gain=Decibels::gainToDecibels(float(value),-60.f);return;}
    if(op==2){l.pan=float(value);return;}
    if(op==7){changed();return;}
    if(op==6){showAudio(ref.lane);return;}
    if(op==8){showAudio(ref.lane);return;}
    if(op==3||op==4){remember();if(op==3)l.mute=!l.mute;else l.solo=!l.solo;changed();return;}
    if(op==5){
      PopupMenu m;m.addItem(1,"0   Master",true,l.bus.isEmpty());
      for(int n=1;n<=consoleCount();++n)m.addItem(n+1,"FX "+String(n),true,beat.projectRow(row).fx==n);
      menu(m,[this,ref](int n){
        if(!n||!isPositiveAndBelow(ref.lane,int(song.lanes.size())))return;
        auto& l=song.lanes[ref.lane];int dest=channelAt(n-1)-1;
        if(dest==ref.lane)return;
        if(dest>=0&&dest<int(song.lanes.size())){std::set<int> seen;if(reaches(dest,ref.lane,seen))return;}
        remember();ensureStrips(dest+1);
        l.bus=dest<0?String():song.lanes[dest].rack->id;changed();
      });
    }
  };
}
void showProjectAudio(){
  projectAudioMode=true;audioSource.clear();automationSource=-1;
  refreshProjectSources();bindProjectAudio();beat.setProjectView(true);openView(2);refreshPage();
}

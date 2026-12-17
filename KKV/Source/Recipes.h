const std::vector<Recipe>& Vox::recipes(){
 static const std::vector<Recipe> bank=[]{
    static constexpr float values[9][12] = {
        {0,0,0,-80,20,0,3,0,375,25,0,45},
        {0,8,-2,-65,85,-18,3,14,375,25,18,48},
        {0,12,-3,-65,90,-22,4,23,420,35,30,72},
        {0,3,-2,-70,70,-16,2.5f,12,330,22,24,65},
        {0,18,-4,-58,110,-24,4,10,250,20,12,38},
        {0,2,-1,-75,65,-14,2,4,180,12,8,25},
        {0,5,-3,-65,80,-18,3,32,500,42,15,55},
        {0,32,-6,-60,100,-22,4,8,220,18,10,32},
        {0,0,-1,-70,80,-15,2.5f,0,375,25,0,45}
    };
    static constexpr const char* ids[] = {"input","drive","output","gate","lowcut","comp","ratio","delay","time","feedback","verb","room"};
    StringArray titles={"Default / Clean","Melodic Rap","Emo Rap / Atmosphere","Dreamy R&B","Dark Trap","Intimate Vocal","Wide Echo","Gritty Lead","Clean Studio"};
    std::vector<Recipe> r;
    for(int i=0;i<9;i++){Recipe item{titles[i],{}};for(int j=0;j<12;j++)item.values.push_back({ids[j],values[i][j]});item.values.push_back({"limitOn",1});if(i==5)item.values.push_back({"output",-5});r.push_back(item);}
    struct Style{const char* title;float hp,cut,ratio,tune,ms,air,drive,dbl,echo,space,out;int comp,sat,verb;};
    Style styles[]={
      {"Glass Hearts  /  Melodic rap",82,-20,3,73,24,2,9,10,14,13,-2,1,1,1},
      {"After Midnight  /  Emo rap",92,-23,4,84,16,1,14,17,24,26,-2,2,2,3},
      {"Neon Orbit  /  Modern trap",105,-21,4,100,8,3,12,14,18,7,-3,1,1,2},
      {"Velvet  /  Contemporary R&B",75,-18,2.7f,52,48,2.3f,6,9,14,19,-1,2,1,1},
      {"Spotlight  /  Pop",95,-21,3.5f,65,32,3,5,7,8,13,-3,3,1,1},
      {"Close Mic  /  Intimate",68,-16,2,28,85,1,4,0,0,6,-1,2,1,2},
      {"Skyline  /  Metalcore clean",94,-23,4,58,31,2,15,19,11,14,-3,4,2,3},
      {"Front Row  /  Hardcore",110,-22,5,0,35,1,27,7,0,5,-4,1,2,2},
      {"White Heat  /  Fry",126,-24,5,0,35,-1,22,11,4,7,-5,4,3,1},
      {"Iron Lung  /  False cord",80,-21,4,0,35,-2,19,9,2,8,-4,3,2,2},
      {"Abyss  /  Deathcore",61,-24,6,0,35,-2,25,14,6,10,-5,4,3,3},
      {"Choir  /  Fifth above",100,-19,3,65,38,2,5,32,15,22,-2,2,1,3},
      {"Violet Sky  /  Atmosphere",105,-18,2,43,70,1,5,20,30,40,-2,2,2,4},
      {"Hotline  /  Telephone",280,-22,5,0,35,0,26,0,5,2,-5,1,3,2},
      {"Cassette  /  Lo-fi",190,-20,3,22,80,-3,31,5,16,9,-2,2,2,2},
      {"Raw Diary  /  Distressed rap",108,-22,4,24,62,-1,38,12,7,6,-6,1,3,2},
      {"Lucid Melody",78,-22,3.4f,77,21,2,6,9,22,16,-3,2,1,1},
      {"Dark Room",68,-25,2.5f,36,64,-3,10,0,8,8,-3,2,2,2},
      {"Neon Ascension",101,-20,3.6f,100,5,3,8,26,15,16,-4,1,1,1},
      {"Velvet Midnight",83,-25,2.4f,49,58,1,7,13,12,22,-3,2,2,3},
      {"After Hours Glow",90,-19,3.1f,62,33,3,6,18,15,21,-3,3,1,1},
      {"Astral Trap",107,-21,4,100,4,1,14,17,33,14,-4,1,2,4},
      {"Hybrid Aggression",95,-25,5,15,49,1,30,10,4,6,-5,4,3,2},
      {"Modern Anthem",89,-24,4,72,26,2,16,24,12,12,-4,3,2,1},
      {"Cinematic Clean",70,-18,2,42,78,1,6,14,22,34,-3,2,1,4},
      {"Controlled Fury",124,-24,6,0,35,-1,29,8,0,4,-6,4,3,2},
      {"Low Abyss",57,-22,5,0,35,-3,20,7,4,7,-5,1,2,2}
    };
    int idx=0;for(auto s:styles){
     Recipe a{s.title,{{"lowcut",s.hp},{"comp",s.cut},{"ratio",s.ratio},{"pitchEnabled",s.tune>0?1.f:0.f},{"pitchStrength",s.tune},{"pitchSpeed",s.ms},{"mode",s.tune>=84?1.f:0.f},
       {"human",s.tune>=84?0.f:35.f},{"model",float(s.comp)},{"sat",float(s.sat)},{"drive",s.drive},{"colourMix",s.sat==3?24.f:38.f},{"verbType",float(s.verb)},{"verb",s.space},
       {"room",s.verb==4?90.f:54.f},{"delay",s.echo},{"time",idx==14?235.f:375.f},{"echoType",float(idx%3)},{"sync",idx==14?0.f:1.f},{"division",float(idx%4)},
       {"essOn",1},{"sDepth",idx>=7&&idx<=10?9.f:5.f},{"eqOn",1},{"gain1",idx==10?2.f:-1.6f},{"gain2",idx==13?6.f:1.3f},{"gain3",s.air},
       {"doubleOn",s.dbl?1.f:0.f},{"double",s.dbl},{"harmony",idx==11?7.f:idx==10?-5.f:0.f},{"chorusOn",idx==3||idx==12||idx==14?1.f:0.f},{"chorus",idx==12?30.f:11.f},{"width",120},
       {"makeup",4},{"knee",5},{"parallel",85},{"limitOn",1},{"gate",idx>=7&&idx<=10?-47.f:-65.f},{"output",s.out},{"highcut",idx==13?3500.f:idx==14?6600.f:22000.f}}};
     if(idx>=16){
       a.values.push_back({"duckEcho",s.echo>15?46.f:12.f});
       a.values.push_back({"duckRoom",s.space>18?38.f:12.f});
       a.values.push_back({"rider",s.ratio<4?22.f:12.f});
     }
     r.push_back(a);idx++;
    }return r;
 }();return bank;
}
void Processor::factory(int i){
 if(!isPositiveAndBelow(i,int(recipes().size())))return;
 for(auto* param:getParameters())if(auto* q=dynamic_cast<AudioProcessorParameterWithID*>(param))
  if(q->getValue()!=q->getDefaultValue()){q->beginChangeGesture();q->setValueNotifyingHost(q->getDefaultValue());q->endChangeGesture();}
 for(auto& kv:recipes()[i].values)set(kv.first,kv.second);
 order=pack(unpack(pack(initial())));current=i;revision++;
}

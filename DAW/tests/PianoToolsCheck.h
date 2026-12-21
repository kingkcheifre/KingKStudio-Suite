inline bool checkPianoTools(){
  using namespace juce;
  ValueTree a("Note");a.setProperty("beat",.13,nullptr);a.setProperty("length",.5,nullptr);
  a.setProperty("pitch",60,nullptr);a.setProperty("velocity",91,nullptr);
  a.setProperty("technique",7,nullptr);a.setProperty("stroke",2,nullptr);
  auto b=a.createCopy();b.setProperty("pitch",67,nullptr);
  Array<ValueTree> input{a,b};kks::PianoToolSettings settings;
  auto output=kks::transformPianoNotes(input,settings);
  if(output.size()!=2||std::abs(double(output[0]["beat"])-.25)>1.e-6||double(a["beat"])!=.13)return false;
  settings.mode=kks::PianoToolSettings::chop;settings.subdivisions=4;
  output=kks::transformPianoNotes(input,settings);
  if(output.size()!=8||int(output[0]["technique"])!=7||int(output[0]["stroke"])!=2)return false;
  settings.mode=kks::PianoToolSettings::arpeggiate;settings.grid=.25;
  output=kks::transformPianoNotes(input,settings);
  if(output.size()!=2||int(output[1]["pitch"])!=67)return false;
  settings.mode=kks::PianoToolSettings::randomize;settings.velocity=20;settings.timing=.02;
  auto again=kks::transformPianoNotes(input,settings);output=kks::transformPianoNotes(input,settings);
  return again.size()==output.size()&&again[0].isEquivalentTo(output[0])&&int(a["velocity"])==91;
}

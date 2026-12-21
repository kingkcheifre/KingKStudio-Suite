inline bool checkProjectEngineering(){
  using namespace juce;
  kks::MixRecall original;
  original.engineerApproved=true;original.protectedRacks.insert("rack-a");
  kks::NativeControl move;move.rack="rack-b";move.slot="slot-1";move.parameter="low";
  move.value[0]=.4f;move.value[1]=.45f;original.nativeMoves.push_back(move);
  XmlElement doc("Project");original.save(doc);
  kks::MixRecall restored;restored.read(doc);
  if(!restored.engineerApproved||restored.protectedRacks.count("rack-a")!=1)return false;
  if(restored.nativeMoves.size()!=1||restored.nativeMoves[0].parameter!="low"||
     std::abs(restored.nativeMoves[0].value[1]-.45f)>1.e-5f)return false;
  kks::Slot external;external.desc.pluginFormatName="VST3";
  external.desc.fileOrIdentifier=File::getSpecialLocation(File::tempDirectory).getChildFile("External.vst3").getFullPathName();
  external.desc.manufacturerName="KingK Audio";
  if(kks::NativeControl::owned(external))return false;
  XmlElement legacy("Project");restored.read(legacy);
  return !restored.engineerApproved&&restored.protectedRacks.empty()&&
         restored.engineerRow==-1&&restored.studioRow==-1;
}

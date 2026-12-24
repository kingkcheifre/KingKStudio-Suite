#pragma once
// Export choices are independent of the live transport and project state.
struct ProductionPlan {
  struct Source { int channel; String name; std::vector<int> channels; bool dry=false; String folder; }; // -1 mix, -2 premaster, -3 click
  std::vector<Source> sources;
  bool enabled=false, realtime=false, dither=false, flac=false, mono=false, ceiling=false, autoTail=false, incomplete=false, monitor=false, wetDry=false;
  bool zip=false, subfolders=false, includeProject=false, numberNames=false;
  String prefix;
  bool inserts=true, sends=true, buses=true, master=true, faders=true;
  int normalization=0; // 0 none, 1 linked peak, 2 linked loudness
  float targetPeak=-1.f, targetLufs=-14.f, ceilingDb=-1.f, clickLevel=1.f;
};
struct ProductionJobSettings {
  Song source;
  ProductionPlan plan;
  File parent;
  String name;
  int rate=48000, bits=24;
  int scope=1, range=1, tailMode=1;
  std::vector<bool> checked;
  double begin=0,end=0,tail=0;
};

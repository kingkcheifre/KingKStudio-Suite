// Additional parameters are appended after the original parameter list.
// Existing p0..p11 IDs and their normalized ranges remain unchanged.
struct T {enum {F3,G3,Q3,S3,E3,F4,G4,Q4,S4,E4,F5,G5,Q5,S5,E5,Mode,Slope,Resolution,Output,Analyzer,Learn};};
struct S {enum {Dynamics,DynamicOn,Mode,Low,High,Meter,Character};};
struct G {enum {Detection,Source,Sidechain,Low,High,Monitor,Lookahead,Behavior,Hysteresis};};
struct R {enum {Detection,Display,Tonal,Sibilance,TonalSolo,SibilanceSolo,Mode,Smoothing,Lookahead,Quality,Output,Delta};};
struct M {enum {Range,AutoKey,Notes,Humanize,Flex,Engine,Detune,Mode};};
struct V {enum {HighPass,LowPass,Tone,Rta,Intensity};};
struct N {enum {Mode,Quality,HighPass,HighCut,Smoothing,Link,Learn,Reset,Resolution,Analyzer};};
struct D {enum {Division,Mode,FadeIn,FadeOut,Smooth,Low,High,Link};};
struct I {enum {Output,Threshold,Link,SoftClip,Mode,Stereo,Input,EditChannel,InputLeft,InputRight};};
inline static constexpr Spec extraSpecs[total][32]={
  {{"Band 3 Hz",20,20000,1000,1," Hz"},{"Band 3 dB",-18,18,0,.1f," dB"},{"Band 3 Q",.2f,12,1,.01f,""},{"Band 3 shape",0,3,0,1,""},{"Band 3 enabled",0,1,1,1,""},
   {"Band 4 Hz",20,20000,5000,1," Hz"},{"Band 4 dB",-18,18,0,.1f," dB"},{"Band 4 Q",.2f,12,1,.01f,""},{"Band 4 shape",0,3,0,1,""},{"Band 4 enabled",0,1,1,1,""},
   {"Band 5 Hz",20,20000,12000,1," Hz"},{"Band 5 dB",-18,18,0,.1f," dB"},{"Band 5 Q",.2f,12,1,.01f,""},{"Band 5 shape",0,3,2,1,""},{"Band 5 enabled",0,1,1,1,""},
   {"Mode",0,3,0,1,""},{"Slope",0,2,0,1,""},{"Resolution",0,2,2,1,""},{"Output",-24,24,0,.1f," dB"},{"Analyzer",0,3,2,1,""},{"Learn target",0,1,0,1,""}},
  {{"Dynamics",-1,1,0,.01f,""},{"Dynamics enabled",0,1,0,1,""},{"Saturation mode",0,5,0,1,""},
   {"Low cut",20,500,20,1," Hz"},{"High cut",3000,20000,20000,1," Hz"},{"Meter",0,1,0,1,""},
   {"Character",0,100,50,.1f," %"}},
  {{"Detection",0,2,0,1,""},{"Source",0,1,0,1,""},{"Sidechain",0,1,0,1,""},
   {"Low cut",20,10000,20,1," Hz"},{"High cut",1000,20000,20000,1," Hz"},{"Monitor",0,3,3,1,""},
   {"Lookahead",0,10,0,.1f," ms"},{"Behavior",0,2,0,1,""},{"Hysteresis",0,12,0,.1f," dB"}},
  {{"Detection",0,3,0,1,""},{"Display",0,2,1,1,""},{"Tonal volume",-24,12,0,.1f," dB"},
   {"Sibilance volume",-24,12,0,.1f," dB"},{"Tonal solo",0,1,0,1,""},{"Sibilance solo",0,1,0,1,""},
   {"Mode",0,3,0,1,""},{"Smoothing",0,100,30,.1f," %"},{"Lookahead",0,10,0,.1f," ms"},
   {"Quality",0,2,1,1,""},{"Output",-24,24,0,.1f," dB"},{"Delta",0,1,0,1,""}},
  {{"Vocal range",0,3,0,1,""},{"Auto key",0,1,0,1,""},{"Note mask",1,4095,4095,1,""},
   {"Humanize",0,100,0,.1f," %"},{"Flex tune",0,100,0,.1f," %"},{"Engine",0,1,0,1,""},
   {"Detune",-100,100,0,.1f," cents"},{"Correction mode",0,3,0,1,""}},
  {{"HP frequency",20,2000,20,1," Hz"},{"LP frequency",1000,20000,20000,1," Hz"},
   {"Tone",0,2,1,1,""},{"RTA",0,1,1,1,""},{"Intensity",0,100,100,.1f," %"}},
  {{"Mode",0,2,0,1,""},{"Quality",0,2,1,1,""},{"High pass",20,1000,20,1," Hz"},
   {"High cut",1000,20000,20000,1," Hz"},{"Smoothing",0,100,30,.1f," %"},{"Link channels",0,1,1,1,""},
   {"Learn noise",0,1,0,1,""},{"Reset noise",0,1,0,1,""},{"Resolution",0,2,1,1,""},
   {"Analyzer",0,1,1,1,""}},
  {{"Rhythm",0,10,0,1,""},{"Time mode",0,2,0,1,""},{"Fade in",0,100,0,.1f," %"},
   {"Fade out",0,100,0,.1f," %"},{"Smooth",0,100,0,.1f," %"},{"Low cut",20,20000,20,1," Hz"},
   {"High cut",20,20000,20000,1," Hz"},{"Link band",0,1,0,1,""}},
  {{"Output",-24,12,0,.1f," dB"},{"Threshold",-24,0,0,.1f," dB"},{"Link",0,1,1,1,""},
   {"Soft clip",0,1,0,1,""},{"Mode",0,2,1,1,""},{"Stereo control",0,2,0,1,""},
   {"Input trim",-24,24,0,.1f," dB"},{"Input channel",0,2,1,1,""},
   {"Left input trim",-24,24,0,.1f," dB"},{"Right input trim",-24,24,0,.1f," dB"}}
};

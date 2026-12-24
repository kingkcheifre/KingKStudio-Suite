// Mixer snapshots. Columns are strip gain, low shelf, air shelf, compression,
// attack, drive, decay in seconds, overhead send and room send.
struct VoiceMix { float db,low,air,comp,attack,drive,decay,oh,room; };
struct DrumMix {
  VoiceMix kick,snare,tom,cymbal;
  float width,overhead,room,master,roomComp,roomAir;
};
static constexpr DrumMix drumMixes[]={
  // Dry close microphones. Keep the primary overhead for cymbal-only sources.
  {{0,0,0,0,0,0,6,0,0},{-1,0,0,0,0,0,6,0,0},{-2,0,0,0,0,0,6,0,0},{-5,0,0,0,0,0,6,1,0},
   1,0,0,0,0,0},
  // Modern Metalcore: short, bass-weighted kick, fast snare crack, longer tom bloom.
  {{-2,4.8f,4,.48f,.16f,.30f,.65f,.75f,.52f},{-1.4f,2.2f,7,.52f,.16f,.30f,1.4f,.85f,.70f},
   {-3,3.2f,2.1f,.36f,.44f,.10f,.72f,.38f,.28f},{-6.5f,-4,1.2f,.14f,.08f,.02f,4.8f,.94f,.30f},
   1.22f,-2.8f,-6.8f,-1.5f,.45f,-1.7f},
  // Deathcore
  {{-2.8f,4,6,.64f,.72f,.25f,.13f,.16f,.06f},{-2,2.8f,5,.64f,.64f,.22f,.39f,.31f,.25f},
   {-3.6f,4,3.4f,.55f,.55f,.49f,.28f,.23f},{-7.2f,-6,1,.23f,.12f,.05f,2.6f,.88f,.24f},
   1.35f,-3.5f,-8,-2,.64f,-2},
  // Hardcore
  {{-2.1f,2.7f,3.2f,.42f,.48f,.22f,.24f,.32f,.21f},{-.8f,3.1f,2.8f,.48f,.67f,.27f,.49f,.48f,.48f},
   {-2.8f,2,2,.41f,.46f,.62f,.45f,.41f},{-6,-3,1.7f,.20f,.16f,.08f,3,.91f,.42f},
   .97f,-3.1f,-4.5f,-2.4f,.72f,-.5f},
  // Nu Metal
  {{-2.5f,5.5f,1.6f,.56f,.37f,.23f,.31f,.18f,.14f},{-1.6f,.7f,5,.48f,.40f,.2f,.34f,.33f,.18f},
   {-3.2f,4.5f,.7f,.49f,.31f,.88f,.33f,.29f},{-7,-4,-.6f,.25f,.06f,.03f,2.9f,.81f,.28f},
   1.09f,-3.6f,-7,-1.7f,.55f,-2.5f},
  // Progressive Metal
  {{-1.6f,2.3f,4,.28f,.39f,.06f,.21f,.25f,.13f},{-1.9f,1,3,.3f,.41f,.07f,.67f,.5f,.33f},
   {-2.3f,2.2f,2.6f,.24f,.36f,.91f,.46f,.30f},{-6.6f,-3.5f,2,.09f,.09f,.01f,5,.98f,.34f},
   1.48f,-2.1f,-6,-1.2f,.22f,-1},
  // Arena Rock
  {{-2,3,2,.32f,.29f,.13f,.55f,.56f,.64f},{-2,2,3,.41f,.35f,.16f,1.6f,.81f,1},
   {-3,3,1,.28f,.26f,1.55f,.77f,.82f},{-4,-2,.8f,.15f,.06f,.04f,5,.99f,.76f},
   1.28f,-1,0,-2,.55f,.6f},
  // Classic Metalcore
  {{-2,4,5,.52f,.52f,.23f,.29f,.29f,.36f},{-2,2.8f,4,.54f,.48f,.20f,.72f,.70f,.86f},
   {-3,3,2,.41f,.37f,.72f,.46f,.52f},{-4,-3,1,.21f,.05f,.02f,4,.94f,.42f},
   1.14f,-2,-2,-2,.92f,-1}
};
static_assert(std::size(drumMixes)==8);
// Trigger, snare bottom, overhead spill on close mics, parallel blend,
// room reverb, shell gate threshold, master trim.
struct MicMix {float trigger,bottom,spot,parallel,verb,gate,trim;};
static constexpr MicMix inputMixes[]={
  {-60,0,0,0,0,0,0}, {-11,-6,-5,.19f,.03f,.013f,2.5f},
  {-6,-9,-7,.12f,0,.023f,3.f}, {-60,-4,-3,.25f,.07f,.003f,4.f},
  {-16,-8,-6,.22f,.04f,.008f,2.5f}, {-22,-7,-4,.08f,.04f,.004f,2.5f},
  {-60,-5,-4,.15f,.22f,.002f,2.5f}, {-12,-5,-5,.32f,.09f,.009f,3.5f}
};

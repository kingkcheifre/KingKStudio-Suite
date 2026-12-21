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
  // Rock
  {{-1.5f,3.2f,1.5f,.32f,.29f,.13f,.37f,.36f,.26f},{-1.2f,2,2,.36f,.35f,.12f,.86f,.56f,.49f},
   {-2.5f,2.6f,1,.27f,.26f,1.1f,.5f,.45f},{-5.8f,-2.5f,.8f,.15f,.06f,.04f,4.6f,.93f,.49f},
   1.14f,-2.5f,-4.8f,-1.8f,.39f,-1.4f},
  // Pop / R&B
  {{-1.3f,4.3f,.8f,.42f,.19f,.09f,.29f,.12f,.05f},{-2.6f,-.8f,3.5f,.38f,.24f,.08f,.31f,.24f,.16f},
   {-4,1.1f,1.6f,.35f,.13f,.47f,.25f,.15f},{-8,-5,2.4f,.21f,-.05f,.01f,2.1f,.82f,.18f},
   .83f,-3.8f,-9,-1,.27f,-3}
};
static_assert(std::size(drumMixes)==8);

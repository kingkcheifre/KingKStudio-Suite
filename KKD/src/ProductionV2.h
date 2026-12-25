// Factory calibration offsets in dB, ordered kick, snare, tom, hat, metal,
// overhead, room, master. These are relative to the existing source profiles.
// Each bank has a different microphone layout and recording level.
namespace DrumCalibration {
struct Bank { float kick,snare,tom,hat,metal,oh,room,master; float color; };
static constexpr Bank banks[] = {
  {3.0f,3.5f,3.0f,-2.0f,-2.5f,-1.0f,-1.5f,1.0f,1.0f}, // legacy
  {2.0f,2.5f,2.0f,-1.0f,-1.5f, 0.0f,-1.0f,3.0f,.35f}, // Muldjord
  {2.5f,3.0f,2.5f,-1.5f,-2.0f,-1.0f,-1.5f,2.0f,.55f}, // Naked
  {6.0f,6.0f,6.0f,-2.0f,-2.5f,-1.0f,-1.5f,2.0f,1.0f} // Crocell
};
inline int family(int i) noexcept {
  if(i<2)return 0;
  if(i<5||i==23)return 1;
  if(i>=5&&i<=8)return 3;
  if(i>=9&&i<=13&&i!=12)return 2;
  return 4;
}
inline float trim(const Bank& b,int family) noexcept {
  switch(family){case 0:return b.kick;case 1:return b.snare;
    case 2:return b.tom;case 3:return b.hat;default:return b.metal;}
}
}

// Session-local semantic frame. Roles use the same indices as Roles::names.
// A turn carries constraints and its subject forward, never an audio preset.
#include "ProposalDelta.h"
struct Direction {
  std::shared_ptr<const ProposalDelta> delta;
  double relativeAmount=0;
  bool protectOnly=false;
  int focus=0,protect=0,turn=0;
  double level=0,weight=1;
  bool tight=false,smooth=false,compatible=false,hold=false,referenceLevel=false,referenceTone=false,focusOnly=false;
  Goals goal;
  bool targets(int k)const{return (focus&(1<<k))!=0;}
  bool keep(int k)const{return (protect&(1<<k))!=0;}
  static int subjects(String s){
    int mask=0;
    auto words=StringArray::fromTokens(s," .,;-!?/","");
    for(auto w:words){
      if(w=="kick"||w=="kicks")mask|=2;
      if(w=="bass"||w=="808"||w=="sub")mask|=4;
      if(w=="snare")mask|=8;
      if(w.startsWith("guitar")||w=="gtr")mask|=16;
      if(w.startsWith("vocal")||w=="vox"||w=="singer"||w=="voice")mask|=32;
      if(w.startsWith("cymbal")||w=="hats")mask|=64;
      if(w=="drum"||w=="drums"||w=="kit")mask|=202;
    }
    return mask;
  }
  static Direction interpret(String text,int style,const Direction& prev,bool follow,bool mastering){
    Direction x;
    auto t=text.toLowerCase().trim().replaceCharacter(0x2019,39);
    auto contains=[&](StringArray phrases){for(auto s:phrases)if(t.contains(s))return true;return false;};
    bool global=contains({"entire mix","whole mix","everything","all channels","overall"});
    String main=t,except;
    for(String token:{" without "," but keep "," and keep "," except "," don't "," do not "}){
      int pos=main.indexOf(token);if(pos>=0){except+=main.substring(pos)+" ";main=main.substring(0,pos);}
    }
    auto& g=x.goal;g=Goals::parse(main,follow&&prev.turn?0:style);
    x.turn=follow?prev.turn+1:1;x.focus=subjects(main);
    x.protect=subjects(except);
    if(main.contains("leave ")&&main.contains("unchanged")){
      x.protectOnly=main.startsWith("leave ")&&main.endsWith("unchanged");
      x.protect|=subjects(main.fromFirstOccurrenceOf("leave ",false,false));x.focus&=~x.protect;
    }
    x.hold=except.contains("loud")||except.contains("volume")||contains({"same loudness","same level","no louder","keep the level","keep loudness","unchanged level"});
    x.compatible=t.contains("mono");x.tight=main.contains("tight")||main.contains("mud")||main.contains("boomy");
    x.smooth=main.contains("harsh")||main.contains("sibilan")||main.contains("tame the highs")||main.contains("piercing");
    x.referenceLevel=main.contains("match")&&(main.contains("level")||main.contains("loud")||main.contains("volume"));
    x.referenceTone=main.contains("match")&&(main.contains("ton")||main.contains("reference")||main.contains("spectrum"));
    if(contains({"replicate","like this mix","match this mix","like the reference","match this track"}))
      x.referenceTone=x.referenceLevel=true;
    if(x.referenceLevel)g.loud=0;
    if(main.contains("memphis may fire")){
      g.heavy=true;g.drive+=.14;g.punch+=.52;g.space+=.12;g.tilt+=.4;g.bottom-=.38;
      g.tags+="modern metalcore / tight lows, vocal focus, wide guitars (style only)  ";
    }
    if(main.contains("heavier")||main.contains("thicker")){g.drive+=.21;g.bottom+=.35;g.punch+=.18;g.tags+="weight  ";}
    if(main.contains("analog")){g.drive+=.1;g.tags+="soft saturation  ";}
    if(main.contains("wider")||main.contains("broader"))g.space=.24;
    if(main.contains("harsh")&&except.contains("dull"))g.tilt=0;
    g.preserve|=except.contains("transient")||except.contains("punch")||except.contains("attack");
    if(contains({"slightly","a bit","a little","subtle","gently"}))x.weight=.52;
    if(contains({"much more","much less","significantly"}))x.weight=1.35;
    if(main.contains("prominent")||main.contains("forward")||main.contains("bring up")||main.contains("lift")||main.contains("louder"))x.level=1;
    if(main.contains("quieter")||main.contains("back off")||main.contains("turn down")||main.contains("less prominent")||main.contains("lower the"))x.level=-1;
    if(main.contains("less punch"))g.punch=-.4;
    if(main.contains("less warm")){g.tilt=.55;g.drive=-.12;g.bottom=-.25;}
    if(main.contains("less reverb"))g.ambience=-.06;
    if(main.startsWith("don't ")||main.startsWith("do not ")){x.protect|=x.focus;x.focus=0;}
    if(follow&&prev.turn){
      bool implicit=!x.focus&&!global&&!x.referenceTone&&!x.referenceLevel;
      if(implicit)x.focus=prev.focus;
      if(!global)x.protect|=prev.protect&~x.focus;
      if(!g.loud&&!x.referenceLevel)x.hold|=prev.hold;
      if(!main.contains("more compression"))g.preserve|=prev.goal.preserve;
      x.compatible|=prev.compatible;
      bool relative=contains({"of that","of it","even more","too much","a bit less","a little less","a little more","a bit more","back it off"})||t=="more"||t=="less";
      if(relative&&!x.level&&g.tags.isEmpty()){
        double sign=contains({"less","too much","back it off"})?-1.:1.;
        if(implicit&&prev.delta){x.delta=prev.delta;x.relativeAmount=sign;}
        auto& p=prev.goal;g.tilt=sign*p.tilt;g.bottom=sign*p.bottom;g.space=sign*p.space;
        g.punch=sign*p.punch;g.drive=sign*p.drive;g.ambience=sign*p.ambience;g.loud=sign*p.loud;
        x.level=sign*prev.level;x.tight=prev.tight;x.smooth=prev.smooth;
        g.tags+=sign<0?"ease previous move  ":"extend previous move  ";
      }
    }
    if(main.contains("no louder"))g.loud=0;
    if(x.hold){g.loud=0;g.tags+="hold loudness  ";}
    if(x.compatible)g.tags+="mono safe  ";
    if(x.tight)g.tags+="low-end control  ";
    if(x.smooth)g.tags+="adaptive de-harsh  ";
    if(x.referenceLevel||x.referenceTone)g.tags+="reference match  ";
    if(x.level)g.tags+=x.level>0?"bring forward  ":"pull back  ";
    x.focusOnly=!mastering&&x.focus&&(follow||x.level||x.tight||x.hold||x.protect||main.contains("heavier")||main.contains("only"));
    g.kick=x.targets(1);g.bass=x.targets(2);g.guitar=x.targets(4);g.vocal=x.targets(5);
    return x;
  }
};

#include "../Source/StringTuning.h"
#include <cassert>
#include <iostream>
using namespace crown_tuning;
int main(){
    int checked=0;
    auto eq=[&](bool bass,int rows,int mode,const char* notes){
        auto p=resolve(bass,rows,mode,{},0);
        assert(format(p,rows)==notes);++checked;
    };
    eq(false,6,5,"E2 A2 D3 G3 B3 E4");
    eq(false,7,12,"B1 E2 A2 D3 G3 B3 E4");
    eq(false,8,7,"F#1 B1 E2 A2 D3 G3 B3 E4");
    eq(true,4,5,"E1 A1 D2 G2");
    eq(true,5,12,"B0 E1 A1 D2 G2");
    eq(true,6,12,"B0 E1 A1 D2 G2 C3");
    eq(false,6,15,"D2 A2 D3 G3 B3 E4");
    eq(false,6,18,"F1 C2 F2 A#2 D3 G3");
    eq(false,7,18,"F1 C2 F2 A#2 D#3 G3 C4");
    eq(false,8,18,"F1 C2 F2 A#2 D#3 G#3 C4 F4");
    eq(true,4,18,"F0 C1 F1 A#1");
    for(bool bass:{false,true})for(int extra=0;extra<=2;++extra){
        int n=stringCount(bass,extra);
        assert(valid(native(bass,n),bass,n));
        assert(presetAvailable(bass,n,standardMode(bass,n)));
        for(int mode=1;mode<=24;++mode)if(presetAvailable(bass,n,mode)){
            auto p=preset(bass,n,mode);Pitches parsed{};
            assert(parse(format(p,n),bass,n,parsed)&&parsed==p);
            assert(!playable(p,n,p[n-1]-1));
            assert(playable(p,n,p[n-1]));
            assert(playable(p,n,p[0]+24));
            assert(!playable(p,n,p[0]+25));
            for(int i=0;i<n;++i){assert(playable(p,n,p[i]));assert(playable(p,n,p[i]+24));}
            for(int note=12;note<=21;++note)assert(keyswitch(p,n,note,true)==!playable(p,n,note));
            ++checked;
        }
        if(!bass||extra<2)for(int drop=0;drop<=5;++drop){
            auto p=resolve(bass,n,legacy,{},drop);
            for(int row=0;row<n;++row)assert(p[row]==legacyPitch(row,n,drop));
            ++checked;
        }
    }
    Pitches p{};
    assert(parse("F1 C2 F2 Bb2 D3 G3",false,6,p));
    assert(p[5]==29&&p[0]==55);
    assert(parse("29,36,41,46,50,55",false,6,p));
    assert(resolve(false,6,custom,p,0)==p);
    assert(!parse("F1 C2 F2 Bb2 D3",false,6,p));
    assert(!parse("F1 C2 F2 Bb2 D3 G3 E4",false,6,p));
    assert(!parse("F1 C2 F2 Bb2 D3 D3",false,6,p));
    assert(!parse("F1 C2 F2 GARBAGE D3 G3",false,6,p));
    assert(!parse("F1 C2 F2 Bb2 D3 G9",false,6,p));
    assert(!parse("F1 C2 F2 Bb2 D3 G3foo",false,6,p));
    assert(!parse("F1 C2 F2 Bb2 D3 G3",false,8,p));
    assert(keyswitch(resolve(true,4,18,{},0),4,16,true));
    assert(!keyswitch(resolve(true,4,18,{},0),4,17,true));
    assert(regionTuningPenalty(29,29)<regionTuningPenalty(-1,29));
    assert(regionTuningPenalty(29,29)<regionTuningPenalty(40,29));
    std::cout<<"PASS: "<<checked<<" configuration/preset/legacy matrix cases, custom parse, range, keyswitch and sample metadata assertions\n";
}

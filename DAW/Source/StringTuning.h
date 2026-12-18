#pragma once
#include <array>
#include <algorithm>
#include <string>
#include <sstream>
#include <cctype>
#include <cstdlib>

// Independent of JUCE; pitches are MIDI notes, row 0 is the highest string.
namespace crown_tuning {
using Pitches = std::array<int, 8>;
inline constexpr int legacy=0, custom=25, fretCount=24;
inline constexpr const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
inline constexpr int stringCount(bool bass,int extra){return (bass?4:6)+std::clamp(extra,0,2);}
inline constexpr int legacyPitch(int row,int rows,int drop){
    constexpr int guitar[]={64,59,55,50,45,40,35,30};
    return (rows<=5?43-row*5:guitar[row])-(row==rows-1?drop:0);
}
inline constexpr Pitches native(bool bass,int rows){
    Pitches p{};
    for(int i=0;i<rows;++i)p[i]=bass?(rows==6?48:43)-5*i:legacyPitch(i,rows,0);
    return p;
}
inline constexpr bool valid(const Pitches& p,bool bass,int rows){
    if(rows<(bass?4:6)||rows>(bass?6:8))return false;
    for(int i=0;i<rows;++i)
        if(p[i]<(bass?12:24)||p[i]>127-fretCount||(i&&p[i]>=p[i-1]))return false;
    return true;
}
inline constexpr int standardMode(bool bass,int rows){return 1+native(bass,rows)[rows-1]%12;}
inline constexpr Pitches preset(bool bass,int rows,int mode){
    auto p=native(bass,rows);
    if(mode<1||mode>24)return p;
    int root=(mode-1)%12, original=p[rows-1], delta=(root-original%12+12)%12;
    if(delta>0)delta-=12;
    for(int i=0;i<rows;++i)p[i]+=delta+(mode>12&&i<rows-1?2:0);
    return p;
}
inline constexpr bool presetAvailable(bool bass,int rows,int mode){
    if(mode<1||mode>24)return false;
    auto p=preset(bass,rows,mode);
    return valid(p,bass,rows)&&p[rows-1]>=(bass?17:29);
}
inline constexpr Pitches resolve(bool bass,int rows,int mode,const Pitches& user,int drop){
    if(mode==custom&&valid(user,bass,rows))return user;
    if(presetAvailable(bass,rows,mode))return preset(bass,rows,mode);
    if(mode!=legacy||(bass&&rows==6))return native(bass,rows);
    Pitches p{};
    for(int i=0;i<rows;++i)p[i]=legacyPitch(i,rows,drop);
    return p;
}
inline constexpr bool playable(const Pitches& p,int rows,int note){
    for(int i=0;i<rows;++i)if(note>=p[i]&&note<=p[i]+fretCount)return true;
    return false;
}
inline constexpr bool keyswitch(const Pitches& p,int rows,int note,bool modern){
    if(note<12||note>21)return false;
    return modern?!playable(p,rows,note):!(rows==5&&note>=p[4]);
}
inline std::string noteName(int midi){return std::string(names[midi%12])+std::to_string(midi/12-1);}
inline std::string presetName(int mode){
    if(mode==legacy)return "Legacy / bottom-string drop";
    if(mode==custom)return "Custom";
    return mode<=12?std::string(names[mode-1])+" Standard":"Drop "+std::string(names[mode-13]);
}
inline std::string format(const Pitches& p,int rows){
    std::string s;
    for(int i=rows-1;i>=0;--i){if(!s.empty())s+=" ";s+=noteName(p[i]);}
    return s;
}
inline int parseNote(const std::string& t){
    if(t.empty())return -1;
    if(std::isdigit(static_cast<unsigned char>(t[0]))){
        if(t.size()>3||t.find_first_not_of("0123456789")!=std::string::npos)return -1;
        int n=std::atoi(t.c_str());return n<=127?n:-1;
    }
    int pitch=-1;
    switch(std::toupper(static_cast<unsigned char>(t[0]))){
        case 'C':pitch=0;break;case 'D':pitch=2;break;case 'E':pitch=4;break;
        case 'F':pitch=5;break;case 'G':pitch=7;break;case 'A':pitch=9;break;case 'B':pitch=11;break;
        default:return -1;
    }
    size_t i=1;
    if(i<t.size()&&(t[i]=='#'||t[i]=='b'))pitch+=t[i++]=='#'?1:-1;
    auto octave=t.substr(i);
    if(octave.empty()||octave.size()>2||(octave[0]=='-'?octave.size()!=2||octave[1]!='1':octave.find_first_not_of("0123456789")!=std::string::npos))return -1;
    int midi=(std::atoi(octave.c_str())+1)*12+pitch;
    return midi>=0&&midi<=127?midi:-1;
}
inline bool parse(std::string text,bool bass,int rows,Pitches& out){
    if(rows<(bass?4:6)||rows>(bass?6:8))return false;
    std::replace(text.begin(),text.end(),',',' ');
    std::istringstream input(text);Pitches p{};std::string token;
    for(int i=rows-1;i>=0;--i){if(!(input>>token))return false;p[i]=parseNote(token);}
    if(input>>token||!valid(p,bass,rows))return false;
    out=p;return true;
}
// Metadata affinity: prefer exact recorded string tuning; legacy regions remain usable.
inline constexpr int regionTuningPenalty(int recordedOpen,int targetOpen){
    return recordedOpen<0?12:std::min(48,4*(recordedOpen>targetOpen?recordedOpen-targetOpen:targetOpen-recordedOpen));
}
}

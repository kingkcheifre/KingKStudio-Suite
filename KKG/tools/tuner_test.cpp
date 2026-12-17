#include "../Source/Tuner.h"
#include <cstdio>
int main(){for(float f:{30.8677f,46.2493f,82.4069f,110.f,440.f,659.255f}){KkgTuner t;float x[48000];for(int i=0;i<48000;++i)x[i]=.2f*std::sin(6.2831853f*f*i/48000);t.push(x,48000,48000);float got=t.detect();printf("%.3f -> %.3f\n",f,got);if(!(got>0)||std::abs(1200*std::log2(got/f))>10)return 1;}KkgTuner t;float x[48000]{};t.push(x,48000,48000);return t.detect()!=0;}

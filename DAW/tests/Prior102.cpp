#include "../Source/Project.h"
#include <cstdio>
int main(int argc,char**argv){
 juce::ScopedJuceInitialiser_GUI init;
 kks::Library lib;
 for(int i=1;i<argc;++i){
  kks::Song s;
  if(!lib.load(juce::File(argv[i]),s))return 3;
  std::printf("Project %d lanes %d end %.2f\n",i,int(s.lanes.size()),s.end());
  if(s.lanes.empty()||s.end()<=0)return 4;
 }
 return 0;
}


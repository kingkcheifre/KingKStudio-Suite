static int checkMetalShells(Engine& p){
  if(!p.nativeKit||!p.lib->metalReady)return 1;
  p.enableAllBuses();p.prepareToPlay(44100,512);p.human=0;p.autoDoubleKick=false;
  p.feel.v[Feel::RR]=0;p.selectMix(7);
  auto render=[&](int note,int velocity,bool split){
    p.outputs(split);p.reset();std::vector<float> out(44100*2);
    for(int pos=0;pos<44100;pos+=512){
      int n=jmin(512,44100-pos);Buf b(26,n);MidiBuffer m;
      if(!pos)m.addEvent(MidiMessage::noteOn(10,note,(uint8)velocity),0);
      p.processBlock(b,m);
      for(int k=0;k<n;++k)for(int c=0;c<2;++c){
        float v=b.getSample(c,k);if(split)for(int j=c+2;j<26;j+=2)v+=b.getSample(j,k);
        out[(pos+k)*2+c]=v;
      }
    }return out;
  };
  constexpr int ids[]={0,1,2,9,10,11,13},notes[]={36,35,38,48,47,45,41};
  double worst=0;
  for(int i=0;i<7;++i)for(int layer=0;layer<3;++layer){
    int vel=layer==0?25:layer==1?65:115;
    p.silence();p.hit(ids[i],vel,false);
    int shell=Library::metalIndex(ids[i]);
    for(int mic=0;mic<3;++mic)if(p.voices[mic].sample!=p.lib->metal[shell][layer][0][mic].get())return 2;
    auto a=render(notes[i],vel,false),b=render(notes[i],vel,true);
    double peak=0,error=0;
    for(size_t k=0;k<a.size();++k){peak=std::max(peak,double(std::abs(a[k])));error=std::max(error,double(std::abs(a[k]-b[k])));}
    worst=std::max(worst,error);if(peak<1.e-5||error>2.e-5)return 3;
  }
  auto before=p.state();p.selectMix(0);if(!p.recall(*before)||!p.metalShells)return 4;
  before->removeAttribute("sampleBank");before->removeAttribute("restoreNakedAfterRaw");before->removeAttribute("metalShells");if(!p.recall(*before)||p.metalShells)return 5;
  p.chooseBank(2);p.selectMix(0);if(p.bankIndex()!=1)return 6;
  auto raw=p.state();p.selectMix(7);if(p.bankIndex()!=2||!p.recall(*raw))return 7;
  p.selectMix(7);if(p.bankIndex()!=2)return 8;
  printf("Naked shell mapping, three velocities, stereo/split and state recall passed; max error %.9g\n",worst);
  return 0;
}

static int checkBankSelection(Engine& p){
  if(!p.lib->full.ready||!p.lib->metalReady||!p.lib->splashReady)return 1;
  p.enableAllBuses();p.outputs(false);p.prepareToPlay(44100,512);
  p.human=0;p.autoDoubleKick=false;p.feel.v[Feel::RR]=0;
  std::vector<float> renders[3];
  for(int bank=0;bank<3;++bank){
    p.chooseBank(bank);p.selectMix(7);
    if(p.bankIndex()!=bank||p.map[55]!=19)return 2;
    p.silence();p.hit(0,110,false);
    if(bank==2&&p.voices[0].sample!=p.lib->metal[0][2][0][0].get())return 3;
    p.silence();p.reset();renders[bank].resize(22050*2);
    for(int pos=0;pos<22050;pos+=512){
      int n=jmin(512,22050-pos);Buf buf(26,n);MidiBuffer midi;
      if(!pos)midi.addEvent(MidiMessage::noteOn(10,36,(uint8)110),0);
      p.processBlock(buf,midi);
      for(int k=0;k<n;++k)for(int c=0;c<2;++c)renders[bank][2*(pos+k)+c]=buf.getSample(c,k);
    }
    double energy=0;for(float v:renders[bank])energy+=v*v;
    if(energy<1.e-6)return 4;
    auto state=p.state();p.chooseBank((bank+1)%3);
    if(!p.recall(*state)||p.bankIndex()!=bank)return 5;
  }
  for(int a=0;a<3;++a)for(int b=a+1;b<3;++b){
    double diff=0;for(size_t k=0;k<renders[a].size();++k){double d=renders[a][k]-renders[b][k];diff+=d*d;}
    if(diff<1.e-5)return 6;
    printf("Bank %d vs %d difference energy %.9g\n",a,b,diff);
  }
  printf("Three distinct bank renders and project recall passed\n");return 0;
}

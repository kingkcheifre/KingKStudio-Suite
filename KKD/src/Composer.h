#pragma once
// Edit ordinary groove hits so MIDI export, recall and playback share exactly one performance.
struct Composer {
  static void resolve(Clip& c,double tempo){
    auto sort=[&]{std::stable_sort(c.notes.begin(),c.notes.end(),[](const Hit& a,const Hit& b){return a.beat<b.beat;});};
    sort();
    double ready[4]={};int lead=0;
    double reach[2]={0,0};bool started[2]={};
    auto place=[](int key){
      switch(key){case 42:case 46:case 23:return -2.;case 49:return -1.6;
        case 50:return -.7;case 48:return .4;case 45:return 1.;case 43:case 41:return 1.6;
        case 51:case 52:case 57:return 2.;default:return 0.;}
    };
    const double spacing=jlimit(40.,300.,tempo)*.042/60.;
    for(auto& h:c.notes){
      int key=h.key<0?-h.key-1:h.key;
      int limb;
      if(key==44||key==35)limb=3;
      else if(key==36)limb=ready[2]>h.beat&&ready[3]<ready[2]?3:2;
      else{
        auto arrival=[&](int hand){
          return ready[hand]+(started[hand]?std::abs(reach[hand]-place(key))*.024*tempo/60.:0.);
        };
        limb=arrival(lead)<=h.beat||arrival(lead)<=arrival(1-lead)?lead:1-lead;
        auto available=arrival(limb);
        if(started[limb]&&h.beat<available+spacing*.25)h.vel=jmax(1,h.vel-5);
        ready[limb]=available;reach[limb]=place(key);started[limb]=true;
        lead=1-limb;
      }
      h.beat=jmax(h.beat,ready[limb]);
      ready[limb]=h.beat+spacing;
      if(h.beat>=c.length)c.length=std::ceil(h.beat+.25);
    }
    sort();
  }
  static void generate(Clip& c,int genre,int section,int density,int intensity,int seed,double tempo,int fill){
    const int bars=jlimit(1,32,int(std::ceil(c.length/4)));
    const int steps=bars*16;
    Random rng(seed);
    if(section==3){
      c.notes.erase(std::remove_if(c.notes.begin(),c.notes.end(),[&](auto& h){return h.beat>=c.length-fill*.25;}),c.notes.end());
    }else{
      c.notes.clear();c.length=bars*4;c.from=c.to=0;
    }
    auto add=[&](int step,int key,int accent){
      double beat=.25*step;
      if(section==3)beat+=c.length-steps*.25;
      if(step%4)beat+=(rng.nextDouble()-.5)*.012*tempo/60.;
      c.notes.push_back({jmax(0.,beat),key,jlimit(1,127,intensity+accent+rng.nextInt(9)-4)});
    };
    constexpr int toms[]={38,38,50,48,45,43,41,43};
    for(int i=section==3?steps-fill:0;i<steps;++i){
      int s=i%16;
      bool ending=i>=steps-fill;
      if(ending&&section!=0){
        add(i,toms[(i-steps+fill)*8/fill],(i%4==0?9:-6));
        if(i%4==0)add(i,36,4);
        continue;
      }
      bool kick=s==0||s==8,snare=s==4||s==12;
      if(genre==1){kick=s%4==0||rng.nextInt(100)<density;snare=s==8;}
      if(genre==2){kick=s%4==0;snare=s==4||s==12;}
      if(genre==3){kick=s==0||s==7||s==10||s==14;snare=s==8;}
      if(genre==4){
        if(s%2==0){add(i,36,4);add(i,51,-12);}
        else{add(i,38,-3);if(rng.nextInt(100)<density)add(i,35,-9);}
        continue;
      }
      if(genre==0&&!snare&&s%2==0&&rng.nextInt(160)<density)kick=true;
      if(kick)add(i,36,5);
      if(snare)add(i,38,8);
      else if(s%4==3&&rng.nextInt(300)<density)add(i,38,-48);
      if(section==1&&s==0)add(i,49,4);
      else if(!(s%2)||rng.nextInt(160)<density)
        add(i,genre==2&&s%4==2?46:section==1?51:42,s%4?-26:-13);
    }
    resolve(c,tempo);
  }
};

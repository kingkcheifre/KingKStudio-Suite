// One stereo FFT using the real and imaginary lanes for left and right.
// The audio callback writes raw samples only. All analysis happens on the UI timer.
struct Bridge final:Component {
  static constexpr int N=4096,H=144;
  float left[N]{},right[N]{},real[N]{},imag[N]{},window[N]{},db[512]{};
  int head=0,frames=0;
  double corr=0,rms[4]{},peak[4]{},gr=0;
  Image history{Image::RGB,512,H,true};
  std::unique_ptr<Loudness> loud;
  Bridge(){for(int j=0;j<N;j++)window[j]=float(.5-.5*std::cos(MathConstants<double>::twoPi*j/N));}
  void transform(double sr){
    int r=0;
    for(int j=0;j<N;j++){
      int k=(head+j)%N;real[r]=left[k]*window[j];imag[r]=right[k]*window[j];
      int bit=N/2;while(bit&&(r&bit)){r^=bit;bit>>=1;}r|=bit;
    }
    for(int n=2;n<=N;n*=2){
      double phase=-MathConstants<double>::twoPi/n;
      for(int j=0;j<n/2;j++){
        float c=float(std::cos(j*phase)),s=float(std::sin(j*phase));
        for(int a=j;a<N;a+=n){
          int b=a+n/2;float x=c*real[b]-s*imag[b],y=s*real[b]+c*imag[b];
          real[b]=real[a]-x;imag[b]=imag[a]-y;real[a]+=x;imag[a]+=y;
        }
      }
    }
    history.moveImageSection(0,0,0,1,512,H-1);
    for(int x=0;x<512;x++){
      int k=jmax(1,roundToInt(TonePlot::hz(x/511.)*N/sr));
      int end=jmin(N/2,roundToInt(TonePlot::hz((x+1)/511.)*N/sr)-1);
      float value=0;
      for(int i=k;i<=jmax(k,end)&&i<=N/2;i++)
        value=jmax(value,real[i]*real[i]+imag[i]*imag[i]+real[N-i]*real[N-i]+imag[N-i]*imag[N-i]);
      db[x]=10*std::log10(jmax(1.e-10f,value*4/(N*N)));
      float t=jlimit(0.f,1.f,(db[x]+90)/90);
      history.setPixelAt(x,0,KksTheme::workspace(Colour(0xff090e15)).interpolatedWith(Colour(0xff38a9b2),jmin(1.f,t*1.55f)).interpolatedWith(Colour(0xffffce74),jmax(0.f,3*t-2)));
    }
  }
  void drain(Engine& e){
    auto& q=e.feed;auto i=q.read.load(),stop=q.write.load();
    if(i==stop)return;
    if(!loud||loud->sr!=e.sr){loud=std::make_unique<Loudness>(e.sr);frames=head=0;history.clear(history.getBounds());}
    auto& m=*loud;auto last=m.blocks.size();
    double sum[4]{},cross=0,count=double(stop-i);gr=0;std::fill_n(peak,4,0.);
    for(;i!=stop;i++){
      auto f=q.data[i%q.size];float v[]{f.a,f.b,f.l,f.r};
      for(int c=0;c<4;c++){peak[c]=jmax(peak[c],std::abs(double(v[c])));sum[c]+=v[c]*v[c];}
      gr=jmax(gr,-MixReading::db(f.gr));cross+=f.l*f.r;
      left[head]=f.l;right[head]=f.r;head=(head+1)%N;
      m.scanPeak(f.l,f.r);
      for(int c=0;c<2;c++){double a=m.cut[c].tick(m.shelf[c].tick(v[c+2]));m.power+=a*a;}
      if(++m.samples==m.hop)m.flushHop();
    }
    q.read.store(i);frames=jmin(N,frames+int(count));
    for(int c=0;c<4;c++)rms[c]=std::sqrt(sum[c]/count);
    corr=cross/std::sqrt(jmax(1.e-20,sum[2]*sum[3]));
    if(last!=m.blocks.size()){
      auto gate=[&](double floor){double total=0;int n=0;for(auto b:m.blocks)if(b>=floor){total+=b;n++;}return total/jmax(1,n);};
      double floor=std::pow(10.,(-70+.691)/10.);
      m.integrated=m.units(gate(jmax(floor,.1*gate(floor))));
    }
    transform(e.sr);repaint();
  }
  void paint(Graphics& g)override{
    g.fillAll(KksTheme::workspace(Colour(0xff10141b)));Colour gold(0xffefc378),mint(0xff64dbda);
    auto label=[&](int x,int y,int w,String s,Colour colour){
      g.setColour(colour);g.setFont(Font(14.f));g.drawFittedText(s,x,y,w,22,Justification::centredLeft,1);};
    label(10,2,510,"OUTPUT   /   Spectrum     -90 to 0 dBFS",gold);
    g.setColour(KksTheme::workspace(Colour(0xff253041)));
    for(int j=0;j<=6;j++)g.drawHorizontalLine(27+j*24,10,522);
    for(int j=0;j<4;j++)label(10+162*j,172,70,String(20*int(std::pow(10.,j)))+" Hz",mint);
    g.drawImageAt(history,10,199);label(10,344,510,"Spectrogram    /    newest at top",gold);
    Path curve;
    if(frames)for(int j=0;j<512;j++){
      float y=27-jlimit(-90.f,0.f,db[j])*1.6f;
      if(j)curve.lineTo(float(j+10),y);else curve.startNewSubPath(10,y);
    }
    g.setColour(mint);g.strokePath(curve,PathStrokeType(1.6f));
    label(560,2,210,"STEREO   /   M + S",gold);
    g.setColour(KksTheme::workspace(Colour(0xff344153)));g.drawEllipse(555,36,208,208,1);g.drawVerticalLine(659,36,244);g.drawHorizontalLine(140,555,763);
    g.setColour(mint.withAlpha(.52f));
    for(int j=0;j<frames;j+=2){
      auto k=(head+N-j-1)%N;g.fillEllipse(658+52*(left[k]-right[k]),139-52*(left[k]+right[k]),2,2);
    }
    label(550,256,235,"Correlation   "+String(corr,3),mint);
    label(550,292,235,"Limiter GR   "+String(gr,2)+" dB",gold);
    label(790,2,250,"            PEAK          RMS     dBFS",gold);
    for(int c=0;c<4;c++){
      int y=32+69*c;label(790,y,248,StringArray{"IN L","IN R","OUT L","OUT R"}[c],gold);
      label(861,y,84,String(MixReading::db(peak[c]),2),mint);label(940,y,95,String(MixReading::db(rms[c]),2),mint);
      g.setColour(KksTheme::workspace(Colour(0xff253041)));g.fillRect(790,y+26,238,12);g.setColour(mint);
      auto len=[](double z){return roundToInt(238*jlimit(0.,1.,1+MixReading::db(z)/60));};
      g.fillRect(790,y+26,len(rms[c]),12);g.setColour(gold);g.fillRect(790+len(peak[c]),y+25,2,14);
    }
    if(!loud){label(10,382,790,"Play A or B to measure the signal",gold);return;}
    auto& m=*loud;
    label(10,383,1000,"LUFS    Integrated   "+String(m.integrated,1)+"        Short-term   "+String(m.shortTerm,1)+"        Momentary   "+(m.blocks.empty()?String("--"):String(m.units(m.blocks.back()),1))+"        True peak   "+String(m.dbtp(),2)+" dBTP",gold);
  }
};
std::unique_ptr<Bridge> bridge;
void meter(bool enable){
  auto& q=d.engine.feed;q.active=false;
  if(bridge)bridge.reset();
  if(enable){
    q.read.store(q.write.load());bridge=std::make_unique<Bridge>();
    addAndMakeVisible(*bridge);bridge->setBounds(10,101,1060,417);q.active=true;
  }
}

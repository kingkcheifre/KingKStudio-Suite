{
  kks::Loudness meter(48000);AudioBuffer<float> tone(2,480);
  for(int i=0;i<480;i++)for(int ch=0;ch<2;ch++)tone.setSample(ch,i,.1f*std::sin(2.*MathConstants<double>::pi*i/48.));
  for(int block=0;block<400;block++)meter.add(tone,480);
  meter.finish();
  test(std::abs(meter.integrated+20)<.15&&std::abs(meter.shortTerm+20)<.15,"K-weighted stereo 1 kHz reference");
  test(std::abs(meter.dbtp()+20)<.05&&meter.spread<.05,"true peak and steady spread");
  kks::Loudness inter(48000);
  for(int i=0;i<480;i++)tone.setSample(0,i,.8f*std::sin(MathConstants<double>::pi*(i+.5)/2));
  inter.add(tone,480);inter.finish();test(inter.peak>.75&&inter.spectrum.peak<.6,"intersample peak");
  auto temp=s;
  auto& l=temp.lanes[1];l.data=std::make_shared<AudioBuffer<float>>(2,48000);l.rate=48000;l.start=l.offset=l.trim=0;
  for(int c=0;c<2;c++)for(int i=0;i<48000;i++)l.data->setSample(c,i,float((c?.08:.12)*std::sin(2.*MathConstants<double>::pi*i/48.)));
  kks::MasterPass analysis(temp,48000);analysis.width=.6;analysis.reference=src.file;
  analysis.run();
  test(analysis.ready&&analysis.result.contains("Reference")&&analysis.proposed.guard.enabled&&analysis.proposed.width<1&&temp.width==1&&analysis.match<0,"measured A/B, target and reference: "+analysis.result.substring(0,35));
  auto store=dir.getChildFile("Master.kks");kks::Song recalled;
  test(u.lib.save(analysis.proposed,store)&&u.lib.load(store,recalled)&&std::abs(recalled.width-analysis.proposed.width)<.001&&recalled.guard.enabled,"master processing recall");
}

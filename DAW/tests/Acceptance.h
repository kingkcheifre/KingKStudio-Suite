// Called after the native guitar is added in the isolated CrownFlow test.
auto snapshot=[&](Component& comp,String name){
  auto image=comp.createComponentSnapshot(comp.getLocalBounds(),true,1.f);
  auto dest=kks::root().getChildFile(name+".png");TemporaryFile temp(dest);
  {FileOutputStream file(temp.getFile());if(!PNGImageFormat().writeImageToStream(image,file))return false;}
  return temp.overwriteTargetFileWithTemporary();
};
auto checkNeck=[&]{
  auto& view=u.instrument;auto& stage=view.stage;int base=stage.bass?4:6;
  check(stage.getHeight()>0&&stage.isVisible(),"instrument visible "+String(base));
  for(int extra=0;extra<3;extra++){
    int count=base+extra;stage.standard(count);kks::Luthier spec{count,stage.bass};
    bool valid=stage.n==count;
    for(int i=0;i<count;i++){
      float x=.5f*(spec.fret(8)+spec.fret(9));
      valid&=spec.finger(x)==9&&spec.row(x,spec.wire(i,x))==i;
    }
    auto low=stage.lowest();stage.bank.setSelectedId(2,sendNotificationSync);
    valid&=stage.lowest()==low-2&&u.song.lanes[u.number(view.id)-1].sound.performance.values[count-1]==-2;
    auto point=stage.keyRect(48).getCentre().toInt();point.y=stage.getHeight()-6;
    stage.mouseDown(mouse(point,point));valid&=u.notes.count(48)>0;stage.mouseUp(mouse(point,point));valid&=!u.notes.count(48);
    auto neckPoint=Point<float>(spec.fret(3.5f),spec.wire(0,spec.fret(3.5f))).transformedBy(stage.frame()).roundToInt();
    stage.mouseDown(mouse(neckPoint,neckPoint));valid&=stage.held==stage.pitch(0)+4;stage.mouseUp(mouse(neckPoint,neckPoint));
    check(valid,"configuration, tuning, fret and keyboard "+String(count));
    stage.standard(count);
    check(snapshot(view,String(stage.bass?"Bass":"Guitar")+String(count)),"native render "+String(count));
    auto parts=stage.hardware;
    check(parts.strings==count&&parts.tuners==count&&parts.saddles==count&&parts.pickups==2,"render hardware counts "+String(count));
    auto t=stage.frame();
    bool aligned=t.mat00==t.mat11&&t.mat02>=-.01f&&t.mat12>=39.99f&&t.mat12+420*t.mat11<=40.01f+stage.artHeight();
    for(int row=0;row<count;++row)for(int fret=1;fret<=24;++fret){
      float x=spec.fret(fret-.5f);
      auto p=Point<float>(x,spec.wire(row,x)).transformedBy(t).roundToInt().toFloat().transformedBy(t.inverted());
      aligned&=spec.row(p.x,p.y)==row&&spec.finger(p.x)==fret;
    }
    check(aligned,"screen pixel to string and fret "+String(count));
    check(stage.legend.isVisible()&&stage.keyColour(48)!=stage.keyColour(102)&&stage.keyHelp(48).contains("Playable"),"legend and key categories "+String(count));
  }
  stage.standard(base);
};
checkNeck();
{
  auto& stage=u.instrument.stage;stage.timeline(false);
  check(u.page==3&&u.roll.active()==u.beat.active(),"Compose opens bound channel");
  auto n=u.song.clips.size();stage.timeline(true);
  check(u.page==0&&u.song.clips.size()==n+1&&u.song.clips.back().pattern==u.beat.pattern["id"].toString(),"Pattern transfers to arrangement");
}

struct Highlight {
  double anchor=0,from=0,to=0;
  bool editing=false;
  void begin(double point,double start,double stop,double tolerance){
    editing=true;from=start;to=stop;anchor=point;
    if(stop>start){
      if(std::abs(point-start)<=tolerance)anchor=stop;
      else if(std::abs(point-stop)<=tolerance)anchor=start;
    }
    move(point);
  }
  void move(double point){from=jmin(point,anchor);to=jmax(point,anchor);}
  static void menu(Component* parent,std::function<void(int)> fn,bool tempo=false,juce::Point<int> cursor={}){
    PopupMenu m;m.addItem(1,"Play highlighted selection");m.addItem(2,"Loop highlighted selection");
    m.addItem(3,"Export Highlighted Selection");m.addItem(4,"Clear selection");
    if(tempo)m.addItem(5,"Create Tempo Change");
    auto options=PopupMenu::Options().withTargetComponent(parent);
    if(tempo)options=options.withTargetScreenArea(juce::Rectangle<int>{}.withPosition(cursor));
    m.showMenuAsync(options,fn);
  }
};

#pragma once
namespace kks {
using namespace juce;
Image capturePluginPreview(Component& editor);
inline bool usefulPluginPreview(const Image& image){
  if(!image.isValid()||image.getWidth()<32||image.getHeight()<32)return false;
  auto first=image.getPixelAt(0,0);int different=0;
  for(int y=0;y<image.getHeight();y+=jmax(1,image.getHeight()/24))
    for(int x=0;x<image.getWidth();x+=jmax(1,image.getWidth()/32))
      {auto c=image.getPixelAt(x,y);
       if(std::abs(int(c.getRed())-int(first.getRed()))+
          std::abs(int(c.getGreen())-int(first.getGreen()))+
          std::abs(int(c.getBlue())-int(first.getBlue()))>30)++different;}
  return different>12;
}
}

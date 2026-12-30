#pragma once
#include <cstdint>
#include <string>
#include <vector>
class Epub {
 public:
  static inline bool enableGifProbeForTest=false;
  std::string data;
  int getSpineItemsCount() const {return 1;}
  struct SpineItem{std::string href;};
  SpineItem getSpineItem(int) const {return {"chapter2.xhtml"};}
  template<class Out> bool readItemContentsToStream(const std::string&,Out& stream,size_t chunk,bool stop=false)const{
    for(size_t i=0;i<data.size();i+=chunk){
      size_t len=std::min(data.size()-i,chunk);
      if(stream.write((const uint8_t*)data.data()+i,len)!=len)return stop;
    }
    return true;
  }
};

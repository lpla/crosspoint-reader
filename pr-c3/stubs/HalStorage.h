#pragma once
#include <string>
#include <cstring>
#include <algorithm>
#include <cstdint>
inline char input[23500];
inline size_t bytes=0,limit=sizeof(input),requests=0,firstRequest=0;
constexpr int O_WRITE=1,O_CREAT=2,O_TRUNC=4;
class HalFile {
 public:
  bool opened=false;
  size_t offset=0;
  bool open(const char*,const char*) {offset=0;return opened=true;}
  int available() const { return opened ? bytes-offset : 0; }
  int read() { return available()?uint8_t(input[offset++]):-1; }
  size_t read(void* buf,size_t n){if(!requests++)firstRequest=n;n=std::min(n,(size_t)available());memcpy(buf,input+offset,n);offset+=n;return n;}
  size_t write(const void* ptr,size_t n){if(!requests++)firstRequest=n; n=std::min(n,limit-offset);memcpy(input+offset,ptr,n);offset+=n;bytes=std::max(bytes,offset);return n;}
  size_t write(uint8_t){return 0;}
  bool flush(){return false;}
  bool seek(size_t p){if(p>bytes)return false;offset=p;return true;}
  bool seekCur(size_t p){return seek(offset+p);}
  bool close(){opened=false;return true;}
  bool isOpen() const{return opened;}
  explicit operator bool() const{return opened;}
  size_t position()const{return offset;}
  size_t size()const{return bytes;}
};
class HalStorage {
 public:
  HalFile open(const char*,int){return {};}
  bool openFileForRead(const char*,const std::string&,HalFile& f){return f.open("","rb");}
  bool openFileForWrite(const char*,const std::string&,HalFile&){return false;}
  bool exists(const char*)const{return false;}
  bool remove(const std::string&){return false;}
  bool rename(const char*,const char*){return false;}
};
inline HalStorage Storage;
extern "C" unsigned long millis();
extern "C" void delay(uint32_t);

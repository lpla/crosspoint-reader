#include <Epub/Page.h>
#include <Epub/blocks/TextBlock.h>
#include <esp_heap_caps.h>
#include <HalStorage.h>
#include <cstring>
extern "C" int esp_rom_printf(const char*, ...);
extern "C" void vTaskDelay(unsigned);
static constexpr auto caps=MALLOC_CAP_8BIT;
static size_t avail(){return heap_caps_get_free_size(caps);}
static size_t biggest(){return heap_caps_get_largest_free_block(caps);}
static void *hold[600];
static unsigned used;
static size_t free0;
static void releaseAll(){
  while(used) heap_caps_free(hold[--used]);
}
static void squeeze(size_t goal, bool fragmented){
  while(used<590){
    size_t f=avail();
    if(f<goal+150) break;
    size_t n=f-goal;
    size_t want=fragmented ? 1000 : 16384;
    while(want>n-12 || want>biggest()) want/=2;
    if(want<64) break;
    void *p=heap_caps_malloc(want,caps);
    if(!p) break;
    hold[used++]=p;
  }
  if(fragmented) for(unsigned i=4;i<used;i+=6){heap_caps_free(hold[i]); hold[i]=nullptr;}
}
static unsigned hashbuf(){
  unsigned h=2166136261U;for(unsigned i=0;i<bytes;i++)h=(h^(unsigned char)input[i])*16777619;return h;
}
static void make(Page &p,int lines,bool links){
  std::vector<std::string> w{"The","quiet","library","in","the","morning"};
  std::vector<int16_t> x{0,55,120,207,250,302};
  std::vector<EpdFontFamily::Style> styles(w.size(),EpdFontFamily::REGULAR);
  for(int i=0;i<lines;i++){
    auto t=std::make_unique<TextBlock>(w,x,styles,std::vector<uint8_t>{},std::vector<uint16_t>{});
    p.elements.push_back(std::make_unique<PageLine>(std::move(t),0,i*30));
  }
  if(links) for(int i=0;i<8;i++){p.addFootnote("1","note"); p.addLink("target",1,2,3,4);}
}
static bool check(Page *p,int lines,bool links){
  if(!p||p->elements.size()!=lines||p->links.size()!=(links?8:0)||p->footnotes.size()!=(links?8:0))return false;
  for(auto &el:p->elements){
    if(el->getTag()!=TAG_PageLine)return false;
    auto b=static_cast<PageLine*>(el.get())->getBlock();
    if(!b||b->wordCount()!=6||strcmp(b->wordText(5),"morning"))return false;
  }
  return !links||!strcmp(p->links[7].href,"target");
}
static void load(int lines,int goal,bool frag,bool links){
  if(goal)squeeze(goal,frag);
  HalFile f;f.open("","rb");requests=firstRequest=0;
  auto initial=avail(),largest=biggest();
  auto p=Page::deserialize(f);
  auto free1=avail();
  bool ok=check(p.get(),lines,links);p.reset();
  auto end=avail();releaseAll();
  esp_rom_printf("QA read lines=%d links=%d target=%d frag=%d free=%u max=%u request=%u calls=%u ok=%d held=%d lost=%d intact=%d\n",lines,int(links),goal,int(frag),initial,largest,firstRequest,requests,int(ok),int(initial-free1),int(initial-end),heap_caps_check_integrity_all(false));
}
static void scenario(int lines,bool links){
  {
    Page p; make(p,lines,links);
    HalFile f;f.open("","wb");
    bytes=requests=firstRequest=0;limit=sizeof(input);bool ok=p.serialize(f);
    unsigned digest=hashbuf();auto orig=bytes;
    esp_rom_printf("QA write lines=%d links=%d bytes=%u hash=%08x first=%u calls=%u ok=%d\n",lines,int(links),bytes,digest,firstRequest,requests,int(ok));
    for(auto bound : {size_t(0),size_t(550),orig-1}){
      f.seek(0);bytes=requests=0;limit=bound;
      bool result=p.serialize(f);
      esp_rom_printf("QA short limit=%u accepted=%d\n",bound,int(result));
    }
    limit=sizeof(input);f.seek(0);bytes=requests=0;
    squeeze(512,true);auto left=biggest();
    bool result=p.serialize(f);releaseAll();
    esp_rom_printf("QA fragmented_write max=%u first=%u same=%d\n",left,firstRequest,int(result&&bytes==orig&&hashbuf()==digest));
  }
  load(lines,0,false,links);
  if(!links) load(lines,512,true,links);
  free0=avail();
  int failures=0;
  for(int i=0;i<60;i++){
    HalFile f;f.open("","rb");auto p=Page::deserialize(f);
    if(!check(p.get(),lines,links))failures++;
    if(i%8==0)vTaskDelay(1);
  }
  esp_rom_printf("QA repeated=60 failures=%d lost=%d intact=%d\n",failures,int(free0-avail()),heap_caps_check_integrity_all(true));
}
asm(".pushsection .rodata\n"
    ".global realpage\nrealpage:\n.incbin \"../guest/text.bin\"\n"
    ".global notespage\nnotespage:\n.incbin \"../guest/notes.bin\"\n"
    ".global wordspage\nwordspage:\n.incbin \"../guest/words.bin\"\n.popsection\n");
extern "C" const char realpage[], notespage[], wordspage[];
static void replay(const char* label,const char* data, size_t n, int goal, bool fragmented=false) {
  memcpy(input,data,n);bytes=n;limit=sizeof(input);requests=firstRequest=0;
  HalFile f;f.open("","rb");
  if(goal>=2048 && fragmented){
    void *room=heap_caps_malloc(goal,caps);
    void *barrier=heap_caps_malloc(200,caps);
    squeeze(512,true);
    heap_caps_free(room);
    hold[used++]=barrier;
  }else if(goal && !fragmented){
    void *room=heap_caps_malloc(goal,caps);
    squeeze(230,false);
    heap_caps_free(room);
  }else if(goal)squeeze(goal,true);
  size_t initial=avail(),largest=biggest();
  esp_rom_printf("QA attempt %s target=%d free=%u max=%u\n",label,goal,initial,largest);
  auto p=Page::deserialize(f);
  auto held=initial-avail(),first=firstRequest,reads=requests;
  releaseAll();
  if(p)esp_rom_printf("QA elements=%d notes=%d links=%d\n",p->elements.size(),p->footnotes.size(),p->links.size());
  bool same=false;
  if(p){
    f.seek(0);bytes=0;requests=0;
    same=p->serialize(f)&&bytes==n&&memcmp(input,data,n)==0;
  }
  esp_rom_printf("QA file=%s target=%d frag=%d free=%u max=%u request=%u calls=%u ok=%d held=%u same=%d intact=%d\n",label,goal,int(fragmented),initial,largest,first,reads,int(bool(p)),held,int(same),heap_caps_check_integrity_all(false));
  vTaskDelay(1);
}
void setup(){
  esp_rom_printf("QA start page=%u text=%u line=%u free=%u\n",sizeof(Page),sizeof(TextBlock),sizeof(PageLine),avail());
  scenario(20,false);
  scenario(23,true);
  replay("notes",notespage,7522,0);
  replay("words",wordspage,2838,0);
  replay("text",realpage,3521,0);
  replay("text",realpage,3521,512,true);
  replay("notes",notespage,7522,5100,true);
  esp_rom_printf("QA5032_DONE\n");
}
void loop(){vTaskDelay(100);}

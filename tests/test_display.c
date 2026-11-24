#include "baconzero/ssd1306.h"
#include "test_support.h"
typedef struct {uint8_t writes[64][129];size_t sizes[64],count;bool fail;} Bus;
static bool write_bytes(void *ctx,const uint8_t *data,size_t size){Bus *b=ctx;assert(b->count<64&&size<=129);memcpy(b->writes[b->count],data,size);b->sizes[b->count++]=size;return !b->fail;}
int main(void){
 Bus bus={0};Ssd1306 oled;ssd1306_init(&oled,(OledTransport){&bus,write_bytes});Screen screen={0};
 assert(!ssd1306_show(&oled,&screen)&&bus.count==0);
 assert(ssd1306_begin(&oled)&&oled.ready_);
 assert(bus.writes[0][0]==0&&bus.writes[0][1]==0xae);
 assert(bus.sizes[bus.count-1]==2&&bus.writes[bus.count-1][1]==0xaf);
 bus.count=0;screen_set(&screen,0,"AZ 09 >");screen_set(&screen,7,"abcdefghijklmnopqrstuvwxyz");
 screen_set(&screen,99,"ignored");assert(screen.lines[7][21]==0);
 assert(ssd1306_show(&oled,&screen)&&bus.count==16);
 assert(oled.pixels_[0]==0x7e&&oled.pixels_[1]==9);
 for(unsigned i=0;i<8;i++){
  const uint8_t expected[]={0,(uint8_t)(0xb0+i),0,0x10};
  assert(bus.sizes[2*i]==4&&!memcmp(bus.writes[2*i],expected,4));
  assert(bus.sizes[2*i+1]==129&&bus.writes[2*i+1][0]==0x40);
  assert(oled.pixels_[i*128+126]==0&&oled.pixels_[i*128+127]==0);
 }
 bus.fail=true;assert(!ssd1306_show(&oled,&screen)&&!oled.ready_);
 size_t count=bus.count;assert(!ssd1306_show(&oled,&screen)&&bus.count==count);
 bus.fail=false;bus.count=0;assert(ssd1306_begin(&oled));
 assert(ssd1306_show(&oled,&(Screen){0}));for(size_t i=0;i<sizeof(oled.pixels_);i++)assert(oled.pixels_[i]==0);
 puts("display tests passed");
}

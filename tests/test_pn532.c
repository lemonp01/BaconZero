#include "baconzero/pn532.h"
#include "test_support.h"
typedef struct {uint8_t data[262];size_t size;} Bytes;
#define BYTES(...) ((Bytes){.data={__VA_ARGS__},.size=sizeof((uint8_t[]){__VA_ARGS__})})
static const Bytes ack={{0,0,0xff,0,0xff,0},6};
static bool equal(Bytes a,Bytes b){return a.size==b.size&&!memcmp(a.data,b.data,a.size);}
static Bytes reply(uint8_t command,Bytes data){
 Bytes out=BYTES(0,0,0xff,(uint8_t)(data.size+2),(uint8_t)(0-(uint8_t)(data.size+2)),0xd5,(uint8_t)(command+1));
 memcpy(out.data+out.size,data.data,data.size);out.size+=data.size;uint8_t sum=0;
 for(size_t i=5;i<out.size;i++)sum=(uint8_t)(sum+out.data[i]);
 out.data[out.size++]=(uint8_t)(0-sum);out.data[out.size++]=0;return out;
}
typedef struct {Pn532ReadResult result;Bytes data;} Read;
typedef struct {uint64_t time;Read reads[64];size_t read_head,read_count;Bytes writes[64];size_t write_count;bool write_ok;Pn532 reader;} Fixture;
static uint64_t now(void *ctx){return ((Fixture*)ctx)->time;}
static void sleep_ms(void *ctx,uint32_t ms){((Fixture*)ctx)->time+=ms;}
static bool write_frame(void *ctx,const uint8_t *data,size_t size,uint32_t timeout){
 Fixture *f=ctx;assert(timeout&&size<=262&&f->write_count<64);Bytes *b=&f->writes[f->write_count++];memcpy(b->data,data,size);b->size=size;return f->write_ok;
}
static Pn532ReadResult read_frame(void *ctx,uint8_t *data,size_t capacity,size_t *size,uint32_t timeout){
 Fixture *f=ctx;assert(timeout);*size=0;if(!f->read_count)return Pn532ReadResult_NotReady;
 Read r=f->reads[f->read_head++%64];f->read_count--;if(r.result!=Pn532ReadResult_Ready)return r.result;
 if(r.data.size>capacity)return Pn532ReadResult_Overflow;
 memcpy(data,r.data.data,r.data.size);*size=r.data.size;return Pn532ReadResult_Ready;
}
static void enqueue(Fixture *f,Pn532ReadResult result,Bytes data){assert(f->read_count<64);f->reads[(f->read_head+f->read_count++)%64]=(Read){result,data};}
static void response(Fixture *f,uint8_t command,Bytes data){enqueue(f,Pn532ReadResult_Ready,ack);enqueue(f,Pn532ReadResult_Ready,reply(command,data));}
static void initialization(Fixture *f){response(f,0x14,(Bytes){0});response(f,2,BYTES(0x32,1,6,7));response(f,0x12,(Bytes){0});response(f,0x32,(Bytes){0});}
static void init(Fixture *f){*f=(Fixture){.write_ok=true};pn532_init(&f->reader,(Pn532Transport){f,write_frame,read_frame},(Pn532Clock){f,now,sleep_ms});}
static void begin(Fixture *f){init(f);initialization(f);assert(pn532_begin(&f->reader,1000)==Pn532Status_Ok);}
static Bytes last(Fixture *f){assert(f->write_count);return f->writes[f->write_count-1];}
static void test_initialization(void){
 Fixture f;begin(&f);assert(f.reader.initialized_&&f.reader.firmware_.major==1&&f.reader.firmware_.minor==6&&f.write_count==4);
 assert(equal(f.writes[0],BYTES(0,0,0xff,5,0xfb,0xd4,0x14,1,0,1,0x16,0)));
 assert(equal(f.writes[1],BYTES(0,0,0xff,2,0xfe,0xd4,2,0x2a,0)));
 assert(equal(f.writes[2],BYTES(0,0,0xff,3,0xfd,0xd4,0x12,4,0x16,0)));
 assert(equal(f.writes[3],BYTES(0,0,0xff,6,0xfa,0xd4,0x32,5,0,0,1,0xf4,0)));
 assert(PN532_I2C_ADDRESS==0x24);
}
static void test_uid_lengths(void){
 Fixture f;begin(&f);const uint8_t lengths[]={4,7,10};
 for(size_t n=0;n<3;n++){
  uint8_t length=lengths[n];Bytes data=BYTES(1,1,0,4,8,length);
  for(uint8_t i=0;i<length;i++)data.data[data.size++]=i+1;
  response(&f,0x4a,data);TypeATag tag;
  assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_Ok&&tag.uid_size==length&&tag.atqa==4&&tag.sak==8&&tag.uid[length-1]==length);
  assert(equal(last(&f),BYTES(0,0,0xff,4,0xfc,0xd4,0x4a,1,0,0xe1,0)));
  response(&f,0x32,(Bytes){0});assert(pn532_field_off(&f.reader,250)==Pn532Status_Ok);
  assert(equal(last(&f),BYTES(0,0,0xff,4,0xfc,0xd4,0x32,1,0,0xf9,0)));
 }
}
static void test_no_target(void){
 Fixture f;begin(&f);response(&f,0x4a,BYTES(0));TypeATag tag={.uid={0xab},.uid_size=4};
 assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_NoTarget&&tag.uid_size==0&&tag.uid[0]==0);
}
static void test_timeout(void){
 Fixture f;begin(&f);enqueue(&f,Pn532ReadResult_NotReady,(Bytes){0});response(&f,0x4a,BYTES(0));TypeATag tag;
 assert(pn532_scan(&f.reader,&tag,20)==Pn532Status_NoTarget&&f.time==5);
 enqueue(&f,Pn532ReadResult_Ready,ack);assert(pn532_scan(&f.reader,&tag,13)==Pn532Status_Timeout&&f.time==18);
 assert(equal(last(&f),ack));response(&f,0x4a,BYTES(0));assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_NoTarget);
}
static void test_io(void){
 Fixture f;begin(&f);TypeATag tag;enqueue(&f,Pn532ReadResult_Ready,BYTES(0,0,0xff,0xff,0,0));
 assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_InvalidFrame&&equal(last(&f),ack));
 enqueue(&f,Pn532ReadResult_IoError,(Bytes){0});assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_IoError&&equal(last(&f),ack));
 enqueue(&f,Pn532ReadResult_Overflow,(Bytes){0});assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_Overflow);
 f.write_ok=false;assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_IoError&&!f.reader.initialized_);
}
static void frame_failure(Bytes frame,Pn532Status expected){
 Fixture f;begin(&f);enqueue(&f,Pn532ReadResult_Ready,ack);enqueue(&f,Pn532ReadResult_Ready,frame);TypeATag tag;
 assert(pn532_scan(&f.reader,&tag,1000)==expected&&tag.uid_size==0);
}
static void test_frame_validation(void){
 Bytes bad=reply(0x4a,BYTES(0));bad.data[4]^=1;frame_failure(bad,Pn532Status_ChecksumError);
 bad=reply(0x4a,BYTES(0));bad.data[bad.size-2]^=1;frame_failure(bad,Pn532Status_ChecksumError);
 bad=reply(0x4a,BYTES(0));bad.size--;frame_failure(bad,Pn532Status_InvalidFrame);
 bad=reply(0x4a,BYTES(0));bad.data[0]=1;frame_failure(bad,Pn532Status_InvalidFrame);
 frame_failure(reply(0x40,BYTES(0)),Pn532Status_InvalidFrame);
 frame_failure(BYTES(0,0,0xff,1,0xff,0x7f,0x81,0),Pn532Status_Unsupported);
 frame_failure(BYTES(0,0,0xff,0xff,0xff,1,0,0xff),Pn532Status_Unsupported);
 frame_failure(reply(0x4a,(Bytes){.size=17}),Pn532Status_Overflow);
}
static void test_invalid_lengths(void){
 const Bytes cases[]={ {0},BYTES(0,0),BYTES(2,1,0,4,8,4,1,2,3,4),BYTES(1,2,0,4,8,4,1,2,3,4),BYTES(1,1,0,4,8,5,1,2,3,4,5),BYTES(1,1,0,4,8,7,1,2,3,4),BYTES(1,1,0,4,8,255)};
 for(size_t i=0;i<BZ_COUNT(cases);i++)frame_failure(reply(0x4a,cases[i]),Pn532Status_InvalidFrame);
}
static void test_preconditions(void){
 Fixture f;init(&f);TypeATag tag;
 assert(pn532_scan(&f.reader,&tag,1000)==Pn532Status_NotInitialized);
 assert(pn532_field_off(&f.reader,250)==Pn532Status_NotInitialized);
 assert(pn532_begin(&f.reader,0)==Pn532Status_InvalidArgument&&!f.write_count);
 response(&f,0x14,(Bytes){0});response(&f,2,BYTES(0x33,1,6,7));assert(pn532_begin(&f.reader,1000)==Pn532Status_Unsupported&&!f.reader.initialized_);
 initialization(&f);assert(pn532_begin(&f.reader,1000)==Pn532Status_Ok);
 assert(pn532_scan(&f.reader,&tag,0)==Pn532Status_InvalidArgument);
}
int main(void){test_initialization();test_uid_lengths();test_no_target();test_timeout();test_io();test_frame_validation();test_invalid_lengths();test_preconditions();puts("PN532: 8 test groups passed");}

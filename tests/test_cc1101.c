#include "baconzero/cc1101.h"
#include "test_support.h"
typedef enum {Rx_none,Rx_good,Rx_crc_bad,Rx_overflow,Rx_malformed,Rx_maximum} Rx;
typedef struct {
 uint8_t registers[64],fifo[64],sent[64];size_t fifo_size,sent_size;
 uint64_t now,event_at;uint8_t state,version;Rx incoming;
 bool fail,tx_stuck,underflow,overflow_flag,unstable;unsigned status_reads,reset_count,tx_bytes;
} FakeRadio;
static bool reset(void *ctx){FakeRadio *s=ctx;++s->reset_count;s->state=1;memset(s->registers,0,64);s->fifo_size=0;return !s->fail;}
static bool transfer(void *ctx,const uint8_t *tx,uint8_t *rx,size_t size){
 FakeRadio *s=ctx;if(s->fail)return false;memset(rx,0,size);
 if(size==1){
  uint8_t c=tx[0];if(c==0x36||c==0x3d)s->state=1;if(c==0x39)s->state=0;
  if(c==0x3a){s->fifo_size=0;s->overflow_flag=false;}if(c==0x3b)s->tx_bytes=0;
  if(c==0x34){s->state=0x0d;s->event_at=s->now+2;}if(c==0x35){s->state=0x13;s->event_at=s->now+2;}return true;
 }
 if(tx[0]==0x7f){s->sent_size=size-1;memcpy(s->sent,tx+1,size-1);s->tx_bytes=(unsigned)(size-1);}
 else if(tx[0]==0xff){assert(size-1<=s->fifo_size);memcpy(rx+1,s->fifo,size-1);s->fifo_size-=size-1;memmove(s->fifo,s->fifo+(size-1),s->fifo_size);}
 else if((tx[0]&0xc0)==0xc0){
  assert(size==2);switch(tx[0]&0x3f){
   case 0x30:rx[1]=0;break;case 0x31:rx[1]=s->version;break;
   case 0x35:rx[1]=s->unstable?(uint8_t)((++s->status_reads%2)+1):s->state;break;
   case 0x3a:rx[1]=(uint8_t)(s->tx_bytes|(s->underflow?0x80:0));break;
   case 0x3b:rx[1]=(uint8_t)(s->fifo_size|(s->overflow_flag?0x80:0));break;default:assert(false);
  }
 }else{assert(!(tx[0]&0x80));unsigned address=tx[0]&0x3f;for(size_t i=1;i<size;i++)s->registers[address++]=tx[i];}
 return true;
}
static uint64_t now(void *ctx){return ((FakeRadio*)ctx)->now;}
static void sleep_ms(void *ctx,uint32_t ms){
 FakeRadio *s=ctx;s->now+=ms;if(s->now<s->event_at)return;
 if(s->state==0x13&&!s->tx_stuck){s->state=s->underflow?0x16:1;s->tx_bytes=0;}
 if(s->state==0x0d&&s->incoming!=Rx_none){
  if(s->incoming==Rx_overflow){s->state=0x11;s->overflow_flag=true;return;}
  s->state=1;uint8_t packet[]={2,0xab,0xcd,0xd8,(uint8_t)(s->incoming==Rx_crc_bad?0x22:0xa2)};
  memcpy(s->fifo,packet,5);s->fifo_size=5;
  if(s->incoming==Rx_malformed)s->fifo[0]=61;
  if(s->incoming==Rx_maximum){memset(s->fifo,0x5a,64);s->fifo_size=64;s->fifo[0]=61;s->fifo[62]=0xd8;s->fifo[63]=0xa2;}
 }
}
int main(void) {
    FakeRadio bus={.state=1,.version=0x14};
    Cc1101 radio;cc1101_init(&radio,(Cc1101Transport){&bus,reset,transfer,now,sleep_ms});
    Cc1101Packet packet;
    CHECK(cc1101_receive(&radio,&packet,1000) == Cc1101Error_not_initialized);
    CHECK(cc1101_begin(&radio,500000000) == Cc1101Error_invalid_argument);
    CHECK(bus.reset_count == 0);
    CHECK(cc1101_begin(&radio,433920000) == Cc1101Error_none);
    CHECK(radio.frequency_hz_ == 433920000);
    CHECK(bus.registers[0x06] == 61 && bus.registers[0x08] == 0x05);
    CHECK(bus.registers[0x0D] == 0x10 && bus.registers[0x0E] == 0xB0 && bus.registers[0x0F] == 0x71);
    CHECK(bus.registers[0x3E] == 0x60);
    CHECK(cc1101_set_frequency(&radio,915000000) == Cc1101Error_none);
    CHECK(bus.registers[0x3E] == 0x8E);
    CHECK(cc1101_set_frequency(&radio,700000000) == Cc1101Error_invalid_argument);
    CHECK(radio.frequency_hz_ == 915000000);
    {const uint32_t hz[]={300000000u, 348000000u, 387000000u, 464000000u, 779000000u, 928000000u};for(size_t i=0;i<BZ_COUNT(hz);i++){
        CHECK(cc1101_valid_frequency(hz[i]));}}
    {const uint32_t hz[]={0u, 299999999u, 348000001u, 386999999u, 464000001u, 778999999u, 928000001u};for(size_t i=0;i<BZ_COUNT(hz);i++){
        CHECK(!cc1101_valid_frequency(hz[i]));}}
    const uint8_t bytes[] = {0xAB, 0xCD};
    CHECK(cc1101_transmit(&radio,NULL,2,500) == Cc1101Error_invalid_argument);
    CHECK(cc1101_transmit(&radio,bytes,62,500) == Cc1101Error_invalid_argument);
    CHECK(cc1101_transmit(&radio,bytes, 2, 0) == Cc1101Error_invalid_argument);
    CHECK(cc1101_transmit(&radio,bytes,2,500) == Cc1101Error_none);
    CHECK((bus.sent_size==3 && !memcmp(bus.sent,(uint8_t[]){2,0xAB,0xCD},3)));
    CHECK(bus.state == 1);
    bus.tx_stuck = true;
    const uint64_t before = bus.now;
    CHECK(cc1101_transmit(&radio,bytes, 2, 5) == Cc1101Error_timeout);
    CHECK(bus.now - before == 5 && bus.tx_bytes == 0 && bus.state == 1);
    bus.tx_stuck = false;
    bus.underflow = true;
    CHECK(cc1101_transmit(&radio,bytes,2,500) == Cc1101Error_overflow);
    bus.underflow = false;
    bus.incoming = Rx_good;
    CHECK(cc1101_receive(&radio,&packet,1000) == Cc1101Error_none);
    CHECK(packet.size == 2 && packet.data[0] == 0xAB && packet.data[1] == 0xCD);
    CHECK(packet.rssi_dbm == -94 && packet.lqi == 0x22);
    bus.incoming = Rx_maximum;
    CHECK(cc1101_receive(&radio,&packet,1000) == Cc1101Error_none && packet.size == 61);
    bus.incoming = Rx_crc_bad;
    CHECK(cc1101_receive(&radio,&packet,1000) == Cc1101Error_crc_mismatch && packet.size == 0);
    bus.incoming = Rx_overflow;
    CHECK(cc1101_receive(&radio,&packet,1000) == Cc1101Error_overflow && packet.size == 0);
    CHECK(!bus.fifo_size && !bus.overflow_flag && bus.state == 1);
    bus.incoming = Rx_malformed;
    CHECK(cc1101_receive(&radio,&packet,1000) == Cc1101Error_overflow && packet.size == 0);
    bus.incoming = Rx_none;
    CHECK(cc1101_receive(&radio,&packet, 4) == Cc1101Error_timeout && packet.size == 0);
    CHECK(cc1101_sleep(&radio) == Cc1101Error_none && bus.state == 0);
    CHECK(cc1101_wake(&radio) == Cc1101Error_none && bus.state == 1);
    CHECK(cc1101_sleep(&radio) == Cc1101Error_none);
    CHECK(cc1101_transmit(&radio,bytes,2,500) == Cc1101Error_none && bus.state == 1);
    bus.unstable = true;
    CHECK(cc1101_transmit(&radio,bytes,2,500) == Cc1101Error_timeout);
    CHECK(!radio.initialized_);
    bus.unstable = false;
    bus.version = 0xFF;
    CHECK(cc1101_begin(&radio,433920000) == Cc1101Error_device_not_found);
    bus.fail = true;
    CHECK(cc1101_begin(&radio,433920000) == Cc1101Error_io);
    printf("CC1101 tests passed\n");
}

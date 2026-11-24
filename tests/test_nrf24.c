#include "baconzero/nrf24.h"
#include "test_support.h"
typedef struct {
 uint8_t registers[32],rx_address[5],tx_address[5],sent[32],incoming[32];size_t sent_size,incoming_size;
 uint64_t now,event_at;uint32_t pulse_us;bool ce,rx_ready,tx_pending,stuck,max_retry,fail_spi,fail_ce,absent;uint8_t status;
} FakeNrf;
static bool transfer(void *ctx,const uint8_t *tx,uint8_t *rx,size_t size){
 FakeNrf *s=ctx;if(s->fail_spi)return false;memset(rx,0,size);rx[0]=s->status;
 if(s->absent){memset(rx,0xff,size);return true;}
 if(size==1){if(tx[0]==0xe1)s->tx_pending=false;if(tx[0]==0xe2)s->rx_ready=false;return true;}
 if(tx[0]==0xa0){assert(size==33);memcpy(s->sent,tx+1,32);s->sent_size=32;s->tx_pending=true;}
 else if(tx[0]==0x61){assert(size==33&&s->incoming_size==32&&s->rx_ready);memcpy(rx+1,s->incoming,32);s->rx_ready=false;}
 else if((tx[0]&0xe0)==0x20){
  unsigned reg=tx[0]&0x1f;
  if(reg==0x0a||reg==0x10){assert(size==6);memcpy(reg==0x0a?s->rx_address:s->tx_address,tx+1,5);}
  else{assert(size==2);if(reg==7)s->status&=(uint8_t)~tx[1];else s->registers[reg]=tx[1];}
 }else{assert(size==2&&tx[0]<=0x1f);rx[1]=tx[0]==0x17?(s->rx_ready?0x10:0x11):s->registers[tx[0]];}
 return true;
}
static bool set_ce(void *ctx,bool high){FakeNrf *s=ctx;if(s->fail_ce)return false;s->ce=high;if(high)s->event_at=s->now+2;return true;}
static uint64_t now(void *ctx){return ((FakeNrf*)ctx)->now;}
static void sleep_ms(void *ctx,uint32_t ms){
 FakeNrf *s=ctx;s->now+=ms;if(s->now<s->event_at||s->stuck)return;
 if(s->tx_pending&&s->registers[0]==0x0e){s->status|=s->max_retry?0x10:0x20;s->tx_pending=false;}
 if(s->ce&&s->registers[0]==0x0f&&s->incoming_size){s->rx_ready=true;s->status|=0x40;}
}
static void delay_us(void *ctx,uint32_t us){FakeNrf *s=ctx;assert(s->ce);s->pulse_us=us;}
static void packet_input(FakeNrf *s,uint8_t length){s->incoming_size=32;s->incoming[0]=length;for(size_t i=1;i<32;i++)s->incoming[i]=(uint8_t)i;}
int main(void) {
    FakeNrf first_bus={0};
    FakeNrf second_bus={0};
    Nrf24 first;nrf24_init(&first,(Nrf24Transport){&first_bus,transfer,set_ce,now,sleep_ms,delay_us});
    Nrf24 second;nrf24_init(&second,(Nrf24Transport){&second_bus,transfer,set_ce,now,sleep_ms,delay_us});
    Nrf24Packet packet;
    CHECK(nrf24_receive(&first,&packet,1000) == Nrf24Error_not_initialized);
    CHECK(nrf24_begin(&first,126,nrf24_default_address) == Nrf24Error_invalid_argument);
    CHECK(first_bus.now == 0);
    CHECK(nrf24_begin(&first,40,nrf24_default_address) == Nrf24Error_none);
    CHECK(first_bus.now == 102 && !first_bus.ce);
    CHECK(first_bus.registers[0] == 0x0E && first_bus.registers[1] == 0);
    CHECK(first_bus.registers[3] == 3 && first_bus.registers[6] == 6);
    CHECK(first_bus.registers[0x11] == 32 && first_bus.registers[0x1C] == 0);
    CHECK(!memcmp(first_bus.tx_address,nrf24_default_address,5));
    CHECK(!memcmp(first_bus.rx_address,nrf24_default_address,5));
    const uint8_t second_address[]={1,2,3,4,5};
    CHECK(nrf24_begin(&second,77, second_address) == Nrf24Error_none);
    CHECK(first.channel_ == 40 && second.channel_ == 77);
    CHECK(!memcmp(first.address_,nrf24_default_address,5) && !memcmp(second.address_,second_address,5));
    CHECK(nrf24_set_channel(&first,125) == Nrf24Error_none && first.channel_ == 125);
    CHECK(nrf24_set_channel(&first,126) == Nrf24Error_invalid_argument && first.channel_ == 125);
    const uint8_t data[]={0xAB, 0xCD};
    CHECK(nrf24_transmit(&first,NULL,1,100) == Nrf24Error_invalid_argument);
    CHECK(nrf24_transmit(&first,data,0,100) == Nrf24Error_invalid_argument);
    CHECK(nrf24_transmit(&first,data,32,100) == Nrf24Error_invalid_argument);
    CHECK(nrf24_transmit(&first,data, 2, 60001) == Nrf24Error_invalid_argument);
    CHECK(nrf24_transmit(&first,data,2,100) == Nrf24Error_none);
    CHECK(first_bus.sent_size == 32 && first_bus.sent[0] == 2);
    CHECK(first_bus.sent[1] == 0xAB && first_bus.sent[2] == 0xCD);
    for(size_t i=3;i<32;i++)CHECK(first_bus.sent[i]==0);
    CHECK(first_bus.pulse_us >= 10 && !first_bus.ce && first_bus.status == 0);
    CHECK(!second_bus.sent_size && second_bus.registers[5] == 77);
    first_bus.stuck = true;
    const uint64_t before = first_bus.now;
    CHECK(nrf24_transmit(&first,data, 2, 7) == Nrf24Error_timeout);
    CHECK(first_bus.now - before == 7 && !first_bus.ce && !first_bus.tx_pending);
    first_bus.stuck = false; first_bus.max_retry = true;
    CHECK(nrf24_transmit(&first,data,2,100) == Nrf24Error_max_retries);
    CHECK(!first_bus.ce && !first_bus.tx_pending && first_bus.status == 0);
    first_bus.max_retry = false;
    packet_input(&first_bus,2);
    CHECK(nrf24_receive(&first,&packet,1000) == Nrf24Error_none);
    CHECK(packet.size == 2 && packet.data[0] == 1 && packet.data[1] == 2);
    CHECK(!first_bus.ce && first_bus.registers[0] == 0x0E && !first_bus.rx_ready);
    packet_input(&first_bus,31);
    CHECK(nrf24_receive(&first,&packet,1000) == Nrf24Error_none && packet.size == 31 && packet.data[30] == 31);
    packet_input(&first_bus,32);
    CHECK(nrf24_receive(&first,&packet,1000) == Nrf24Error_malformed_packet && packet.size == 0);
    packet_input(&first_bus,0);
    CHECK(nrf24_receive(&first,&packet,1000) == Nrf24Error_malformed_packet && packet.size == 0);
    first_bus.incoming_size=0;
    CHECK(nrf24_receive(&first,&packet, 3) == Nrf24Error_timeout && packet.size == 0);
    CHECK(!first_bus.ce && first_bus.registers[0] == 0x0E);
    CHECK(nrf24_sleep(&first) == Nrf24Error_none && first_bus.registers[0] == 0x0C);
    CHECK(nrf24_wake(&first) == Nrf24Error_none && first_bus.registers[0] == 0x0E);
    CHECK(nrf24_sleep(&first) == Nrf24Error_none);
    CHECK(nrf24_transmit(&first,data,2,100) == Nrf24Error_none);
    first_bus.fail_ce = true;
    CHECK(nrf24_receive(&first,&packet,1000) == Nrf24Error_io && !first.initialized_);
    first_bus.fail_ce = false; first_bus.fail_spi = true;
    CHECK(nrf24_begin(&first,40,nrf24_default_address) == Nrf24Error_io);
    first_bus.fail_spi = false; first_bus.absent = true;
    CHECK(nrf24_begin(&first,40,nrf24_default_address) == Nrf24Error_device_not_found && !first.initialized_);
    printf("nRF24 tests passed\n");
}

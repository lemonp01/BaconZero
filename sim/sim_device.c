#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include <string.h>
#include "sim_device.h"

static uint64_t monotonic_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;}
uint64_t sim_uptime_ms(SimDevice *self){return monotonic_ms()-self->started_;}
Result sim_tune(SimDevice *self, Radio radio, uint32_t value) {
    if (self->sleeping_) return Result_unavailable;
    if (radio == Radio_cc1101) {
        if (!((value>=300000000 && value<=348000000) || (value>=387000000 && value<=464000000) ||
              (value>=779000000 && value<=928000000))) return Result_invalid_argument;
    } else if (value>125) return Result_invalid_argument;
    self->tuning_[(unsigned)(radio)] = value;
    self->counts_[(unsigned)radio]=0;
    return Result_ok;
}
Result sim_address(SimDevice *self, Radio radio, const uint8_t *value) {
    if (self->sleeping_) return Result_unavailable;
    if (radio == Radio_cc1101) return Result_invalid_argument;
    memcpy(self->addresses_[(unsigned)radio-1],value,5);
    self->counts_[(unsigned)radio]=0;
    return Result_ok;
}
Result sim_inject(SimDevice *self, Radio radio, const uint8_t* data, size_t size) {
    if (self->sleeping_) return Result_unavailable;
    if (!data || !size || size > (radio == Radio_cc1101 ? 61u : 31u)) return Result_invalid_argument;
    unsigned *count=&self->counts_[(unsigned)radio];
    if (*count>=3) return Result_overflow;
    Packet p = {0}; p.size=size; memcpy(p.data,data,size);
    p.rssi_dbm=-47; p.has_rssi=radio==Radio_cc1101;
    self->inbox_[(unsigned)radio][(*count)++]=p; return Result_ok;
}
Result sim_transmit(SimDevice *self, Radio radio,const uint8_t* data,size_t size) {
    if (self->sleeping_) return Result_unavailable;
    if (!data || !size || size > (radio == Radio_cc1101 ? 61u : 31u)) return Result_invalid_argument;
    // Simulator loopback for CC1101, peer delivery for matched nRF instances.
    if (radio == Radio_cc1101) return sim_inject(self, radio,data,size);
    Radio peer = radio==Radio_nrf0 ? Radio_nrf1 : Radio_nrf0;
    if (self->tuning_[1]==self->tuning_[2] && memcmp(self->addresses_[0],self->addresses_[1],5)==0) {
        // A full receiver FIFO drops packets; TX completion still succeeds.
        (void)sim_inject(self, peer,data,size);
    }
    return Result_ok;
}
Result sim_receive(SimDevice *self, Radio radio,Packet *packet,uint32_t timeout_ms) {
    *packet=(Packet){0};
    if (self->sleeping_) return Result_unavailable;
    if (!timeout_ms || timeout_ms>5000) return Result_invalid_argument;
    unsigned *count=&self->counts_[(unsigned)radio]; Packet *q=self->inbox_[(unsigned)radio];
    if (!*count) return Result_timeout; // Fast, deterministic simulated timeout.
    (*packet)=q[0]; --*count; memmove(q,q+1,*count*sizeof(*q)); return Result_ok;
}
Result sim_scan(SimDevice *self, TypeATag *tag,uint32_t timeout_ms) {
    *tag=(TypeATag){0};
    if (self->sleeping_) return Result_unavailable;
    if (!timeout_ms || timeout_ms>5000) return Result_invalid_argument;
    if (!self->tag_.uid_size) return Result_no_data;
    (*tag)=self->tag_; return Result_ok;
}
Result sim_ir_transmit(SimDevice *self, const IrSignal *signal) {
    if (self->sleeping_) return Result_unavailable;
    if (!(*signal).count || (*signal).count>IR_CAPACITY) return Result_invalid_argument;
    self->ir_=(*signal); self->have_ir_=true; return Result_ok;
}
Result sim_ir_receive(SimDevice *self, IrSignal *signal,uint32_t timeout_ms) {
    *signal=(IrSignal){0};
    if (self->sleeping_) return Result_unavailable;
    if (!timeout_ms || timeout_ms>5000) return Result_invalid_argument;
    if (!self->have_ir_) return Result_timeout;
    (*signal)=self->ir_; self->have_ir_=false; return Result_ok;
}
Result sim_sleep(SimDevice *self) {
    self->sleeping_=true; self->have_ir_=false;
    memset(self->counts_,0,sizeof(self->counts_));
    return Result_ok;
}

static const char *sim_name(SimDevice *self){(void)self;return "desktop simulator (no physical RF)";}
static DeviceStatus sim_status(SimDevice *self){return (DeviceStatus){{true,true,true},true,true,self->sleeping_};}
static uint16_t sim_battery_mv(SimDevice *self){return self->battery_;}
static Result sim_wake(SimDevice *self){self->sleeping_=false;return Result_ok;}
static const char * cb_name(void *ctx){return sim_name(ctx);}
static DeviceStatus cb_status(void *ctx){return sim_status(ctx);}
static uint64_t cb_uptime_ms(void *ctx){return sim_uptime_ms(ctx);}
static uint16_t cb_battery_mv(void *ctx){return sim_battery_mv(ctx);}
static Result cb_tune(void *ctx,Radio r,uint32_t v){return sim_tune(ctx,r,v);}
static Result cb_address(void *ctx,Radio r,const uint8_t *v){return sim_address(ctx,r,v);}
static Result cb_transmit(void *ctx,Radio r,const uint8_t *v,size_t n){return sim_transmit(ctx,r,v,n);}
static Result cb_receive(void *ctx,Radio r,Packet *p,uint32_t t){return sim_receive(ctx,r,p,t);}
static Result cb_scan(void *ctx,TypeATag *p,uint32_t t){return sim_scan(ctx,p,t);}
static Result cb_ir_transmit(void *ctx,const IrSignal *p){return sim_ir_transmit(ctx,p);}
static Result cb_ir_receive(void *ctx,IrSignal *p,uint32_t t){return sim_ir_receive(ctx,p,t);}
static Result cb_sleep(void *ctx){return sim_sleep(ctx);}
static Result cb_wake(void *ctx){return sim_wake(ctx);}
static Result sim_activity(void *context,Radio radio,uint8_t samples,ActivityScan *result){
 SimDevice *self=context;
 if(!result)return Result_invalid_argument;
 *result=(ActivityScan){0};
 if((radio!=Radio_nrf0&&radio!=Radio_nrf1)||!samples||samples>ACTIVITY_MAX_SAMPLES)return Result_invalid_argument;
 if(self->sleeping_)return Result_unavailable;
 const unsigned index=(unsigned)radio-1;
 for(unsigned ch=0;ch<ACTIVITY_CHANNELS;ch++){
  if(self->activity_percent_[index][ch]>100)return Result_io;
 }
 for(unsigned ch=0;ch<ACTIVITY_CHANNELS;ch++)
  result->hits[ch]=(uint8_t)((self->activity_percent_[index][ch]*samples+50)/100);
 result->samples=samples;result->simulated=true;return Result_ok;
}
void sim_device_init(SimDevice *self){
 *self=(SimDevice){0};self->started_=monotonic_ms();self->battery_=3950;
 self->tuning_[0]=433920000;self->tuning_[1]=self->tuning_[2]=40;
 memcpy(self->addresses_[0],"BACON",5);memcpy(self->addresses_[1],"BACON",5);
 self->tag_=(TypeATag){{0x04,0xBA,0xC0,0x01},4,4,8};
 for(unsigned r=0;r<2;r++)for(unsigned ch=0;ch<ACTIVITY_CHANNELS;ch++)
  self->activity_percent_[r][ch]=(ch>=8&&ch<20)?75:(ch>=38&&ch<48)?25:(ch>=73&&ch<81)?50:0;
 self->device=(Device){self,cb_name,cb_status,cb_uptime_ms,cb_battery_mv,cb_tune,cb_address,cb_transmit,cb_receive,cb_scan,cb_ir_transmit,cb_ir_receive,cb_sleep,cb_wake,sim_activity};
}

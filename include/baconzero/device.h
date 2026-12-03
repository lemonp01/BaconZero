#pragma once
#include "baconzero/common.h"
#include "baconzero/infrared.h"
#include "baconzero/pn532.h"
#include "baconzero/activity.h"
/* Callback tables borrow context; keep it alive at a stable address.
 * Required callbacks and object/output pointers must be non-NULL.
 * Operations run synchronously on one owner task; buffers are not retained. */
typedef enum { Result_ok, Result_invalid_argument, Result_unavailable, Result_timeout, Result_no_data, Result_io, Result_checksum, Result_overflow } Result;
typedef enum { Radio_cc1101, Radio_nrf0, Radio_nrf1 } Radio;

typedef struct {uint8_t data[61];size_t size;int16_t rssi_dbm;bool has_rssi;} Packet;
typedef struct {bool radios[3],nfc,infrared,sleeping;} DeviceStatus;
typedef struct {void *context;void (*write)(void*,const char*);} Output;
static inline void output_write(Output *out,const char *text){out->write(out->context,text);}
const char *result_name(Result result);
typedef struct {
 void *context;
 const char *(*name)(void*);
 DeviceStatus (*status)(void*);
 uint64_t (*uptime_ms)(void*);
 uint16_t (*battery_mv)(void*);
 Result (*tune)(void*,Radio,uint32_t);
 Result (*address)(void*,Radio,const uint8_t*);
 Result (*transmit)(void*,Radio,const uint8_t*,size_t);
 Result (*receive)(void*,Radio,Packet*,uint32_t);
 Result (*scan)(void*,TypeATag*,uint32_t);
 Result (*ir_transmit)(void*,const IrSignal*);
 Result (*ir_receive)(void*,IrSignal*,uint32_t);
 Result (*sleep)(void*);
 Result (*wake)(void*);
 /* Optional receive-only monitor; NULL reports unavailable. */
 Result (*activity)(void*,Radio,uint8_t,ActivityScan*);
} Device;
static inline const char * device_name(Device *device){return device->name(device->context);}
static inline DeviceStatus device_status(Device *device){return device->status(device->context);}
static inline uint64_t device_uptime_ms(Device *device){return device->uptime_ms(device->context);}
static inline uint16_t device_battery_mv(Device *device){return device->battery_mv(device->context);}
static inline Result device_tune(Device *device ,Radio radio,uint32_t value){return device->tune(device->context ,radio,value);}
static inline Result device_address(Device *device ,Radio radio,const uint8_t *value){return device->address(device->context ,radio,value);}
static inline Result device_transmit(Device *device ,Radio radio,const uint8_t *data,size_t size){return device->transmit(device->context ,radio,data,size);}
static inline Result device_receive(Device *device ,Radio radio,Packet *packet,uint32_t timeout_ms){return device->receive(device->context ,radio,packet,timeout_ms);}
static inline Result device_scan(Device *device ,TypeATag *tag,uint32_t timeout_ms){return device->scan(device->context ,tag,timeout_ms);}
static inline Result device_ir_transmit(Device *device ,const IrSignal *signal){return device->ir_transmit(device->context ,signal);}
static inline Result device_ir_receive(Device *device ,IrSignal *signal,uint32_t timeout_ms){return device->ir_receive(device->context ,signal,timeout_ms);}
static inline Result device_sleep(Device *device){return device->sleep(device->context);}
static inline Result device_wake(Device *device){return device->wake(device->context);}
static inline Result device_activity(Device *device,Radio radio,uint8_t samples,ActivityScan *result){
 if(!result)return Result_invalid_argument;
 *result=(ActivityScan){0};
 return device->activity?device->activity(device->context,radio,samples,result):Result_unavailable;
}

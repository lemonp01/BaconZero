#pragma once
#include "baconzero/common.h"
typedef enum { Cc1101Error_none, Cc1101Error_invalid_argument, Cc1101Error_not_initialized, Cc1101Error_io, Cc1101Error_timeout, Cc1101Error_device_not_found, Cc1101Error_overflow, Cc1101Error_crc_mismatch } Cc1101Error;

#define CC1101_MAX_PAYLOAD 61
/* SPI mode0 <=4MHz. Callback owns CS, bounds waits and awaits SO low.
 * reset: SCLK high/SI low; pulse CS; wait40us; CS low; await SO;
 * send SRES; await SO; release CS. One task owns each driver. */
typedef struct {
 void *context;
 bool (*reset)(void *context);
 bool (*transfer)(void *context,const uint8_t *tx,uint8_t *rx,size_t size);
 uint64_t (*now_ms)(void *context);
 void (*sleep_ms)(void *context,uint32_t ms);
} Cc1101Transport;
typedef struct { uint8_t data[61]; size_t size; int16_t rssi_dbm; uint8_t lqi; } Cc1101Packet;
typedef struct { Cc1101Transport transport_; bool initialized_,sleeping_; uint32_t frequency_hz_; } Cc1101;
/* 26MHz crystal, 38.38kbps 2FSK, D391 repeated sync, CRC16, no whitening.
 * Initialize with cc1101_init before begin. Timeouts 1..60000 ms. */
void cc1101_init(Cc1101 *self,Cc1101Transport transport);
Cc1101Error cc1101_begin(Cc1101 *self,uint32_t hz);
bool cc1101_valid_frequency(uint32_t hz);
Cc1101Error cc1101_set_frequency(Cc1101 *self,uint32_t hz);
Cc1101Error cc1101_transmit(Cc1101 *self,const uint8_t *data,size_t size,uint32_t timeout_ms);
Cc1101Error cc1101_receive(Cc1101 *self,Cc1101Packet *packet,uint32_t timeout_ms);
Cc1101Error cc1101_sleep(Cc1101 *self);
Cc1101Error cc1101_wake(Cc1101 *self);
const char *cc1101_error_name(Cc1101Error error);

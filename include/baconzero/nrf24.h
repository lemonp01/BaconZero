#pragma once
#include "baconzero/common.h"
#include "baconzero/activity.h"
typedef enum { Nrf24Error_none, Nrf24Error_invalid_argument, Nrf24Error_not_initialized, Nrf24Error_io, Nrf24Error_timeout, Nrf24Error_device_not_found, Nrf24Error_malformed_packet, Nrf24Error_max_retries } Nrf24Error;

#define NRF24_MAX_PAYLOAD 31
extern const uint8_t nrf24_default_address[5];
/* Each module owns distinct CSN/CE; serialize shared SPI mode0 <=8MHz. */
typedef struct {
 void *context;
 bool (*transfer)(void*,const uint8_t*,uint8_t*,size_t);
 bool (*set_ce)(void*,bool);
 uint64_t (*now_ms)(void*);
 void (*sleep_ms)(void*,uint32_t);
 void (*delay_us)(void*,uint32_t);
} Nrf24Transport;
typedef struct { uint8_t data[31]; size_t size; } Nrf24Packet;
typedef struct { Nrf24Transport transport_; bool initialized_,sleeping_; uint8_t channel_,address_[5]; } Nrf24;
/* 1Mbps CRC16, pipe0, no autoACK. 32-byte air payload: length1..31,data,padding.
 * TX success is radio completion, not peer acknowledgment. Timeouts1..60000ms. */
void nrf24_init(Nrf24*,Nrf24Transport);
Nrf24Error nrf24_begin(Nrf24*,uint8_t channel,const uint8_t *address);
Nrf24Error nrf24_set_channel(Nrf24*,uint8_t channel);
Nrf24Error nrf24_set_address(Nrf24*,const uint8_t *address);
Nrf24Error nrf24_transmit(Nrf24*,const uint8_t*,size_t,uint32_t timeout_ms);
Nrf24Error nrf24_receive(Nrf24*,Nrf24Packet*,uint32_t timeout_ms);
/* Finite receive-only sweep, 1..16 samples/channel, 5 second deadline.
 * Preserves channel/address/power state; discards RX FIFO contents.
 * Clears result on failure. A failed cleanup invalidates the driver. */
Nrf24Error nrf24_activity(Nrf24*,uint8_t samples,ActivityScan *result);
Nrf24Error nrf24_sleep(Nrf24*);
Nrf24Error nrf24_wake(Nrf24*);
const char *nrf24_error_name(Nrf24Error);

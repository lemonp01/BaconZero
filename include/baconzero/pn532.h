#pragma once
#include "baconzero/common.h"
typedef enum { Pn532Status_Ok, Pn532Status_NoTarget, Pn532Status_NotInitialized, Pn532Status_Timeout, Pn532Status_IoError, Pn532Status_InvalidFrame, Pn532Status_ChecksumError, Pn532Status_Unsupported, Pn532Status_Overflow, Pn532Status_InvalidArgument } Pn532Status;
typedef enum { Pn532ReadResult_Ready, Pn532ReadResult_NotReady, Pn532ReadResult_IoError, Pn532ReadResult_Overflow } Pn532ReadResult;

#define PN532_FRAME_SIZE 262
#define PN532_I2C_ADDRESS 0x24
/* read_frame consumes status AND full frame in one I2C transaction, strips
 * status, and writes size. Never STOP between a ready status and its frame. */
typedef struct {
 void *context;
 bool (*write_frame)(void*,const uint8_t*,size_t,uint32_t);
 Pn532ReadResult (*read_frame)(void*,uint8_t*,size_t,size_t*,uint32_t);
} Pn532Transport;
typedef struct {void *context;uint64_t (*now_ms)(void*);void (*sleep_ms)(void*,uint32_t);} Pn532Clock;
typedef struct {uint8_t chip,major,minor,support;} Pn532Firmware;
typedef struct {uint8_t uid[10],uid_size;uint16_t atqa;uint8_t sak;} TypeATag;
typedef struct {Pn532Transport transport_;Pn532Clock clock_;bool initialized_;Pn532Firmware firmware_;} Pn532;
void pn532_init(Pn532*,Pn532Transport,Pn532Clock);
Pn532Status pn532_begin(Pn532*,uint32_t timeout_ms);
Pn532Status pn532_scan(Pn532*,TypeATag*,uint32_t timeout_ms);
Pn532Status pn532_field_off(Pn532*,uint32_t timeout_ms);
const char *pn532_status_name(Pn532Status);

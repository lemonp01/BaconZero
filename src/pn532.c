#include <string.h>
#include "baconzero/pn532.h"

static const uint8_t ack[]={0,0,0xff,0,0xff,0};
static const uint8_t sam_configuration = 0x14;
static const uint8_t firmware_version = 0x02;
static const uint8_t set_parameters = 0x12;
static const uint8_t rf_configuration = 0x32;
static const uint8_t list_passive_target = 0x4a;

const char* pn532_status_name(Pn532Status status) {
    switch (status) {
    case Pn532Status_Ok: return "ok";
    case Pn532Status_NoTarget: return "no target";
    case Pn532Status_NotInitialized: return "not initialized";
    case Pn532Status_Timeout: return "timeout";
    case Pn532Status_IoError: return "I2C error";
    case Pn532Status_InvalidFrame: return "invalid frame";
    case Pn532Status_ChecksumError: return "checksum error";
    case Pn532Status_Unsupported: return "unsupported device or frame";
    case Pn532Status_Overflow: return "frame too large";
    case Pn532Status_InvalidArgument: return "invalid argument";
    }
    return "unknown";
}

static void pn532_abort_exchange(Pn532 *self);
static Pn532Status pn532_failed(Pn532 *self,Pn532Status status){pn532_abort_exchange(self);return status;}
static uint32_t pn532_remaining(Pn532 *self, uint64_t started_ms,
                              uint32_t timeout_ms) {
    const uint64_t elapsed = self->clock_.now_ms(self->clock_.context) - started_ms;
    return elapsed >= timeout_ms ? 0 : timeout_ms - (uint32_t)(elapsed);
}

static void pn532_abort_exchange(Pn532 *self) {
    // A host ACK cancels a pending command and restores frame synchronization.
    // Recovery adds at most 10 ms to the requested operation timeout.
    if (!self->transport_.write_frame(self->transport_.context, ack, BZ_COUNT(ack), 10)) self->initialized_ = false;
}

static Pn532Status pn532_read_ready(Pn532 *self, uint8_t* data, size_t *size,
                             uint64_t started_ms, uint32_t timeout_ms) {
    uint32_t left;
    while ((left = pn532_remaining(self, started_ms, timeout_ms)) != 0) {
        (*size) = 0;
        switch (self->transport_.read_frame(self->transport_.context, data, PN532_FRAME_SIZE, size, left)) {
        case Pn532ReadResult_Ready:
            if ((*size) > PN532_FRAME_SIZE) return Pn532Status_Overflow;
            return pn532_remaining(self, started_ms, timeout_ms) ? Pn532Status_Ok : Pn532Status_Timeout;
        case Pn532ReadResult_IoError: return Pn532Status_IoError;
        case Pn532ReadResult_Overflow: return Pn532Status_Overflow;
        case Pn532ReadResult_NotReady:
            self->clock_.sleep_ms(self->clock_.context, (pn532_remaining(self,started_ms,timeout_ms)<5?pn532_remaining(self,started_ms,timeout_ms):5));
            break;
        }
    }
    return Pn532Status_Timeout;
}

static Pn532Status pn532_exchange(Pn532 *self, uint8_t command, const uint8_t* parameters,
                           size_t parameter_size, uint8_t* response,
                           size_t capacity, size_t *response_size,
                           uint32_t timeout_ms) {
    (*response_size) = 0;
    if (timeout_ms == 0 || parameter_size > 253 ||
        (parameter_size && !parameters) || (capacity && !response)) {
        return Pn532Status_InvalidArgument;
    }
    uint8_t frame[PN532_FRAME_SIZE] = {0};
    frame[2] = 0xff;
    frame[3] = (uint8_t)(parameter_size + 2);
    frame[4] = (uint8_t)(0 - frame[3]);
    frame[5] = 0xd4;
    frame[6] = command;
    uint8_t sum = (uint8_t)(0xd4 + command);
    for (size_t i = 0; i < parameter_size; ++i) {
        frame[7 + i] = parameters[i];
        sum = (uint8_t)(sum + parameters[i]);
    }
    frame[7 + parameter_size] = (uint8_t)(0 - sum);
    const uint64_t started = self->clock_.now_ms(self->clock_.context);
    if (!self->transport_.write_frame(self->transport_.context, frame, parameter_size + 9, timeout_ms)) {
        pn532_abort_exchange(self);
        return Pn532Status_IoError;
    }

    size_t size = 0;
    Pn532Status status = pn532_read_ready(self, frame, &size, started, timeout_ms);
    if (status != Pn532Status_Ok) return pn532_failed(self, status);
    if (size != BZ_COUNT(ack) || memcmp(ack,frame,sizeof(ack)) != 0) {
        return pn532_failed(self, Pn532Status_InvalidFrame);
    }
    status = pn532_read_ready(self, frame, &size, started, timeout_ms);
    if (status != Pn532Status_Ok) return pn532_failed(self, status);
    if (size < 8 || frame[0] != 0 || frame[1] != 0 || frame[2] != 0xff) {
        return pn532_failed(self, Pn532Status_InvalidFrame);
    }
    if (frame[3] == 0xff && frame[4] == 0xff) {
        return pn532_failed(self, Pn532Status_Unsupported); // Extended frames are not needed by this driver.
    }
    if ((uint8_t)(frame[3] + frame[4]) != 0) {
        return pn532_failed(self, Pn532Status_ChecksumError);
    }
    const size_t body_size = (size_t)(frame[3]);
    if (size != body_size + 7 || frame[size - 1] != 0) {
        return pn532_failed(self, Pn532Status_InvalidFrame);
    }
    sum = 0;
    for (size_t i = 5; i < size - 1; ++i) {
        sum = (uint8_t)(sum + frame[i]);
    }
    if (sum != 0) return pn532_failed(self, Pn532Status_ChecksumError);
    if (body_size == 1 && frame[5] == 0x7f) return pn532_failed(self, Pn532Status_Unsupported);
    if (body_size < 2 || frame[5] != 0xd5 ||
        frame[6] != (uint8_t)(command + 1)) {
        return pn532_failed(self, Pn532Status_InvalidFrame);
    }
    if (body_size - 2 > capacity) return pn532_failed(self, Pn532Status_Overflow);
    (*response_size) = body_size - 2;
    if ((*response_size)) memcpy(response,frame+7,*response_size);
    return Pn532Status_Ok;
}

Pn532Status pn532_begin(Pn532 *self, uint32_t timeout_ms) {
    self->initialized_ = false;
    self->firmware_ = (Pn532Firmware){0};
    uint8_t data[4] = {0};
    size_t size = 0;
    // Normal SAM mode, virtual-card timeout unused, IRQ enabled. This also exits
    // the PN532's power-up LowVbat state after the board has woken the chip.
    const uint8_t sam[] = {0x01, 0x00, 0x01};
    Pn532Status status = pn532_exchange(self, sam_configuration, sam, sizeof sam, NULL, 0, &size, timeout_ms);
    if (status != Pn532Status_Ok) return status;
    status = pn532_exchange(self, firmware_version, NULL, 0, data, BZ_COUNT(data), &size, timeout_ms);
    if (status != Pn532Status_Ok) return status;
    if (size != 4) return Pn532Status_InvalidFrame;
    if (data[0] != 0x32 || !(data[3] & 0x01)) return Pn532Status_Unsupported;
    self->firmware_ = (Pn532Firmware){data[0], data[1], data[2], data[3]};
    // Preserve default automatic ATR_RES, but disable automatic RATS: v1 only
    // reads Type-A identification, and does not activate ISO14443-4 sessions.
    const uint8_t parameters[] = {0x04};
    status = pn532_exchange(self, set_parameters, parameters, sizeof parameters, NULL, 0, &size, timeout_ms);
    if (status != Pn532Status_Ok) return status;
    // RFConfiguration item 5: MxRtyATR, MxRtyPSL, MxRtyPassiveActivation.
    // 0x01 bounds passive activation instead of the power-up infinite retry.
    const uint8_t retries[] = {0x05, 0x00, 0x00, 0x01};
    status = pn532_exchange(self, rf_configuration, retries, sizeof retries, NULL, 0, &size, timeout_ms);
    self->initialized_ = status == Pn532Status_Ok;
    return status;
}

Pn532Status pn532_scan(Pn532 *self, TypeATag *tag, uint32_t timeout_ms) {
    *tag = (TypeATag){0};
    if (!self->initialized_) return Pn532Status_NotInitialized;
    // InListPassiveTarget turns the RF field on itself, including after pn532_field_off(self).
    const uint8_t parameters[] = {0x01, 0x00}; // One target, Type A at 106 kbps.
    uint8_t data[16] = {0};
    size_t size = 0;
    const Pn532Status status = pn532_exchange(self, list_passive_target, parameters, sizeof parameters,
                                 data, BZ_COUNT(data), &size, timeout_ms);
    if (status != Pn532Status_Ok) return status;
    if (size == 1 && data[0] == 0) return Pn532Status_NoTarget;
    if (size < 6 || data[0] != 1 || data[1] != 1) return Pn532Status_InvalidFrame;
    const uint8_t uid_size = data[5];
    if ((uid_size != 4 && uid_size != 7 && uid_size != 10) || size != 6U + uid_size) {
        return Pn532Status_InvalidFrame;
    }
    tag->uid_size = uid_size;
    tag->atqa = (uint16_t)((data[2] << 8) | data[3]);
    tag->sak = data[4];
    memcpy(tag->uid,data+6,uid_size);
    return Pn532Status_Ok;
}

Pn532Status pn532_field_off(Pn532 *self, uint32_t timeout_ms) {
    if (!self->initialized_) return Pn532Status_NotInitialized;
    const uint8_t parameters[] = {0x01, 0x00}; // RFConfiguration: RF field off.
    size_t size = 0;
    return pn532_exchange(self, rf_configuration, parameters, sizeof parameters, NULL, 0, &size, timeout_ms);
}

void pn532_init(Pn532 *self,Pn532Transport transport,Pn532Clock clock){*self=(Pn532){0};self->transport_=transport;self->clock_=clock;}

#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "baconzero/application.h"

static bool equal(const char* a, const char* b) { return strcmp(a, b) == 0; }
static bool number(const char* s, uint32_t *value) {
    (*value) = 0;
    unsigned base = 10;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    if (!*s) return false;
    for (; *s; ++s) {
        unsigned d = *s >= '0' && *s <= '9' ? (unsigned)(*s - '0') :
            *s >= 'a' && *s <= 'f' ? (unsigned)(*s - 'a' + 10) :
            *s >= 'A' && *s <= 'F' ? (unsigned)(*s - 'A' + 10) : 99;
        if (d >= base || (*value) > (UINT32_MAX - d) / base) return false;
        (*value) = (*value) * base + d;
    }
    return true;
}
static int nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static bool unhex(const char* s, uint8_t* bytes, size_t capacity, size_t *size) {
    const size_t n = strlen(s);
    if (!n || n % 2 || n / 2 > capacity) return false;
    (*size) = n / 2;
    for (size_t i = 0; i < (*size); ++i) {
        int hi = nibble(s[2*i]), lo = nibble(s[2*i+1]);
        if (hi < 0 || lo < 0) return false;
        bytes[i] = (uint8_t)((hi << 4) | lo);
    }
    return true;
}
static void hex(Output *out, const uint8_t* data, size_t size) {
    char text[3] = {0};
    for (size_t i = 0; i < size; ++i) {
        snprintf(text, sizeof(text), "%02X", (unsigned)(data[i]));
        output_write(out, text);
    }
}
static bool report(Output *out, Result result) {
    output_write(out, result == Result_ok ? "OK\n" : "ERROR ");
    if (result != Result_ok) { output_write(out, result_name(result)); output_write(out, "\n"); }
    return result == Result_ok;
}
static const char* available(bool b) { return b ? "ready" : "unavailable"; }

/* 21 groups of four 1 MHz center frequencies fit the handheld's 32-row log.
 * Percentages are averaged threshold-hit fractions, not airtime estimates. */
static bool activity_report(Device *device,Radio radio,uint8_t samples,Output *out) {
    ActivityScan scan={0};
    Result result=device_activity(device,radio,samples,&scan);
    if(result!=Result_ok)return report(out,result);
    if(scan.samples!=samples)return report(out,Result_io);
    for(unsigned ch=0;ch<ACTIVITY_CHANNELS;ch++)
        if(scan.hits[ch]>samples)return report(out,Result_io);
    char text[64];
    snprintf(text,sizeof(text),"ACTIVITY NRF%u RX ONLY\n",(unsigned)radio-1);
    output_write(out,text);
    if(scan.simulated)output_write(out,"SIMULATED / NO RF\n");
    output_write(out,"RPD ~-64dBm threshold\n");
    snprintf(text,sizeof(text),"%u samples/channel\n",(unsigned)samples);output_write(out,text);
    output_write(out,"MHz: 4ch avg hit %\n");
    for(unsigned ch=0;ch<ACTIVITY_CHANNELS;ch+=4){
        unsigned hits=0;
        for(unsigned i=0;i<4;i++)hits+=scan.hits[ch+i];
        const unsigned percent=(100*hits)/(4*samples);
        char bar[7];
        for(unsigned i=0;i<6;i++)bar[i]=i<(percent*6+50)/100?'#':'.';
        bar[6]=0;
        snprintf(text,sizeof(text),"%u-%u %3u%% %s\n",2400+ch,2403+ch,percent,bar);
        output_write(out,text);
    }
    output_write(out,"Not RSSI or protocol\n");
    return true;
}

const char* result_name(Result result) {
    switch (result) {
        case Result_ok: return "ok";
        case Result_invalid_argument: return "invalid argument";
        case Result_unavailable: return "device unavailable";
        case Result_timeout: return "timeout";
        case Result_no_data: return "no data";
        case Result_io: return "I/O failure";
        case Result_checksum: return "checksum failure";
        case Result_overflow: return "buffer overflow";
    }
    return "unknown error";
}

bool application_execute(Application *self, const char* line, Output *out) {
    char buffer[APPLICATION_MAX_LINE + 1];
    size_t length = 0;
    if (!line) return report(out, Result_invalid_argument);
    while (length <= APPLICATION_MAX_LINE && line[length]) ++length;
    if (length > APPLICATION_MAX_LINE) { output_write(out, "ERROR command too long\n"); return false; }
    memcpy(buffer, line, length + 1);
    char* args[8] = {0};
    size_t count = 0;
    char* p = buffer;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        if (count == 8) return report(out, Result_invalid_argument);
        args[count++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') ++p;
        if (*p) *p++ = 0;
    }
    if (!count) return true;
    if (equal(args[0], "help") && count == 1) {
        output_write(out, "BaconZero v1.0.0 commands (integers: decimal or 0xHEX)\n"
                  "  status | help | sleep | wake\n"
                  "  cc1101 freq <Hz> | tx <HEX> | rx [1..5000 ms]\n"
                  "  nrf <0|1> channel <0..125> | address <10 hex digits>\n"
                  "  nrf <0|1> tx <HEX> | rx [1..5000 ms]\n"
                  "  activity <0|1> [1..16 samples/channel] (receive only)\n"
                  "  nfc scan [1..5000 ms]\n"
                  "  ir tx <address> <command> [extended] | rx [1..5000 ms]\n"
                  "CC1101: <=61 bytes; nRF24: <=31 bytes, length-prefixed in a 32-byte air payload.\n"
                  "sleep puts peripherals in standby; wake restores them.\n");
        if (self->extension_ && self->extension_->help) self->extension_->help(self->extension_->context,out);
        return true;
    }
    if (equal(args[0], "status") && count == 1) {
        DeviceStatus s = device_status(self->device_);
        BatteryState b = power_update(&self->power_, device_battery_mv(self->device_));
        char text[256];
        snprintf(text, sizeof(text),
            "BaconZero v1.0.0 | %s | uptime=%llu ms | %s\nCC1101=%s nRF24[0]=%s nRF24[1]=%s NFC=%s IR=%s\n",
            device_name(self->device_), (unsigned long long)(device_uptime_ms(self->device_)),
            s.sleeping ? "standby" : "awake", available(s.radios[0]), available(s.radios[1]),
            available(s.radios[2]), available(s.nfc), available(s.infrared));
        output_write(out, text);
        if (b.valid) {
            snprintf(text, sizeof(text), "Battery=%u mV, approximately %u%%, %s\n",
                (unsigned)(b.millivolts), (unsigned)(b.percent), battery_level_name(b.level));
            output_write(out, text);
        } else output_write(out, "Battery=unknown (sensor unconfigured or reading invalid)\n");
        return true;
    }
    if (equal(args[0], "sleep") && count == 1) return report(out, device_sleep(self->device_));
    if (equal(args[0], "wake") && count == 1) return report(out, device_wake(self->device_));
    if (device_status(self->device_).sleeping) { output_write(out, "ERROR in standby; use wake\n"); return false; }
    if (equal(args[0], "activity")) {
        uint32_t samples=ACTIVITY_DEFAULT_SAMPLES;
        if ((count!=2 && count!=3) || (!equal(args[1],"0")&&!equal(args[1],"1")) ||
            (count==3 && (!number(args[2],&samples)||!samples||samples>ACTIVITY_MAX_SAMPLES)))
            return report(out,Result_invalid_argument);
        return activity_report(self->device_,equal(args[1],"0")?Radio_nrf0:Radio_nrf1,(uint8_t)samples,out);
    }
    uint32_t timeout = 1000;
    if (equal(args[0], "nfc") && count >= 2 && equal(args[1], "scan")) {
        if (count > 3 || (count == 3 && (!number(args[2], &timeout) || !timeout || timeout > 5000)))
            return report(out, Result_invalid_argument);
        TypeATag tag = {0};
        Result result = device_scan(self->device_, &tag, timeout);
        if (result != Result_ok) return report(out, result);
        if (tag.uid_size != 4 && tag.uid_size != 7 && tag.uid_size != 10) return report(out, Result_io);
        output_write(out, "NFC Type A\nUID="); hex(out, tag.uid, tag.uid_size);
        char text[48];
        snprintf(text, sizeof(text), "\nATQA=%04X SAK=%02X\n", (unsigned)(tag.atqa), (unsigned)(tag.sak));
        output_write(out, text);
        return true;
    }
    if (equal(args[0], "ir") && count >= 2) {
        if (equal(args[1], "tx")) {
            uint32_t address=0, command=0;
            if ((count != 4 && count != 5) || !number(args[2], &address) || !number(args[3], &command) ||
                command > 255 || address > 65535 || (count == 5 && !equal(args[4], "extended")) ||
                (count == 4 && address > 255)) return report(out, Result_invalid_argument);
            if (power_update(&self->power_, device_battery_mv(self->device_)).level == BatteryLevel_critical) {
                output_write(out, "ERROR battery critical; recharge before transmit\n"); return false;
            }
            NecFrame frame = {(uint16_t)(address), (uint8_t)(command), count == 5, false};
            IrSignal signal = {0};
            if (encode_nec(&frame, &signal) != IrStatus_ok) return report(out, Result_invalid_argument);
            return report(out, device_ir_transmit(self->device_, &signal));
        }
        if (equal(args[1], "rx")) {
            if (count > 3 || (count == 3 && (!number(args[2], &timeout) || !timeout || timeout > 5000)))
                return report(out, Result_invalid_argument);
            IrSignal signal = {0};
            Result result = device_ir_receive(self->device_, &signal, timeout);
            if (result != Result_ok) return report(out, result);
            NecFrame frame = {0};
            IrStatus decoded = decode_nec(signal.pulses, signal.count, &frame, NecDecodeMode_automatic,25);
            if (decoded != IrStatus_ok) { output_write(out, "ERROR IR "); output_write(out, ir_status_name(decoded)); output_write(out, "\n"); return false; }
            if (frame.repeat) { output_write(out, "IR NEC repeat (no address or command in this frame)\n"); return true; }
            char text[96];
            snprintf(text, sizeof(text), "IR NEC %s address=0x%04X command=0x%02X\n",
                frame.extended ? "extended" : "standard",
                (unsigned)(frame.address), (unsigned)(frame.command));
            output_write(out, text); return true;
        }
        return report(out, Result_invalid_argument);
    }
    Radio radio = {0};
    size_t op = 1;
    if (equal(args[0], "cc1101")) radio = Radio_cc1101;
    else if (equal(args[0], "nrf") && count >= 3) {
        if (equal(args[1], "0")) radio = Radio_nrf0;
        else if (equal(args[1], "1")) radio = Radio_nrf1;
        else return report(out, Result_invalid_argument);
        op = 2;
    } else {
        if (self->extension_) {
            const ExtensionResult result = self->extension_->execute(self->extension_->context,count,(const char *const*)args,self->device_,out);
            if (result != ExtensionResult_not_handled) return result == ExtensionResult_ok;
        }
        output_write(out, "ERROR unknown command; use help\n"); return false;
    }
    if (count <= op) return report(out, Result_invalid_argument);
    if (equal(args[op], "freq") || equal(args[op], "channel")) {
        uint32_t value = {0};
        if (count != op + 2 || !number(args[op + 1], &value) ||
            (radio == Radio_cc1101 ? !equal(args[op], "freq") : !equal(args[op], "channel")))
            return report(out, Result_invalid_argument);
        return report(out, device_tune(self->device_, radio, value));
    }
    if (equal(args[op], "address")) {
        uint8_t value[5] = {0}; size_t size = {0};
        if (radio == Radio_cc1101 || count != op + 2 || !unhex(args[op+1], value, BZ_COUNT(value), &size) || size != 5)
            return report(out, Result_invalid_argument);
        return report(out, device_address(self->device_, radio, value));
    }
    if (equal(args[op], "tx")) {
        Packet packet = {0};
        if (count != op + 2 || !unhex(args[op + 1], packet.data, radio == Radio_cc1101 ? 61 : 31, &packet.size))
            return report(out, Result_invalid_argument);
        if (power_update(&self->power_, device_battery_mv(self->device_)).level == BatteryLevel_critical) {
            output_write(out, "ERROR battery critical; recharge before transmit\n"); return false;
        }
        return report(out, device_transmit(self->device_, radio, packet.data, packet.size));
    }
    if (equal(args[op], "rx")) {
        if (count > op + 2 || (count == op + 2 && (!number(args[op+1], &timeout) || !timeout || timeout > 5000)))
            return report(out, Result_invalid_argument);
        Packet packet = {0};
        Result result = device_receive(self->device_, radio, &packet, timeout);
        if (result != Result_ok) return report(out, result);
        if (packet.size > BZ_COUNT(packet.data)) return report(out, Result_io);
        output_write(out, "RX "); hex(out, packet.data, packet.size);
        if (packet.has_rssi) {
            char text[40]; snprintf(text, sizeof(text), " RSSI=%d dBm", (int)(packet.rssi_dbm)); output_write(out, text);
        }
        output_write(out, "\n"); return true;
    }
    return report(out, Result_invalid_argument);
}

void application_init(Application *self,Device *device,CommandExtension *extension){*self=(Application){0};self->device_=device;self->extension_=extension;}

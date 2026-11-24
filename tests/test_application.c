#include "test_support.h"
#include "baconzero/application.h"
#include "sim_device.h"

typedef struct {SimDevice device;Application application;Capture capture;Output output;} Harness;
static void init(Harness *h){*h=(Harness){0};sim_device_init(&h->device);h->output=(Output){&h->capture,capture_write};application_init(&h->application,&h->device.device,NULL);}
static bool execute(Harness *h,const char *line){h->capture.text[0]=0;return application_execute(&h->application,line,&h->output);}
static bool contains(Harness *h,const char *text){return strstr(h->capture.text,text)!=NULL;}
static const char *repeat(const char *prefix,size_t n,char c){static char buffers[4][512];static unsigned index;char *b=buffers[index++%4];size_t len=strlen(prefix);assert(len+n<512);memcpy(b,prefix,len);memset(b+len,c,n);b[len+n]=0;return b;}
int main(void) {
    Harness h;init(&h);
    CHECK(execute(&h," \t\r\n") && !h.capture.text[0]);
    CHECK(execute(&h,"help") && contains(&h,"BaconZero v1"));
    CHECK(execute(&h,"status") && contains(&h,"desktop simulator") && contains(&h,"approximately 75%"));
    CHECK(!application_execute(&h.application,NULL,&h.output));
    CHECK(!execute(&h,"help ignored"));
    CHECK(!execute(&h,"status ignored"));
    CHECK(!execute(&h,"unknown"));
    CHECK(!execute(&h,"a b c d e f g h i"));

    // Long commands must be rejected atomically, even with a valid prefix.
    CHECK(execute(&h,"cc1101 freq 433920000"));
    CHECK(!execute(&h,repeat("cc1101 freq 315000000",APPLICATION_MAX_LINE,' ')));
    CHECK(h.device.tuning_[0] == 433920000);
    CHECK(execute(&h,repeat("help",APPLICATION_MAX_LINE - 4,' ')));
    CHECK(!execute(&h,repeat("help",APPLICATION_MAX_LINE - 3,' ')) && contains(&h,"too long"));

    const char *bad4[]={"cc1101 freq -1", "cc1101 freq +315000000", "cc1101 freq 4294967296",
             "cc1101 freq 0x100000000", "cc1101 freq 0x", "cc1101 freq 315000000x",
             "cc1101 freq 500000000", "cc1101 channel 20", "nrf 0 freq 433920000",
             "nrf 0 channel 126", "nrf 2 channel 20", "nrf -1 channel 20", "nrf 0 channel 20 extra"};
    for(size_t i=0;i<BZ_COUNT(bad4);i++) {
        CHECK(!execute(&h,bad4[i]));
    }
    CHECK(h.device.tuning_[0] == 433920000 && h.device.tuning_[1] == 40);
    CHECK(execute(&h,"\tcc1101\t freq\t315000000\r\n"));
    CHECK(h.device.tuning_[0] == 315000000);
    CHECK(execute(&h,"nrf 0 channel 0x7D") && h.device.tuning_[1] == 125);
    CHECK(execute(&h,"nrf 0 channel 40"));

    const char *bad3[]={"cc1101 tx", "cc1101 tx A", "cc1101 tx ZZ", "cc1101 tx 0xAA",
             "cc1101 tx AA more", "nrf 0 tx GG", "nrf 0 address AABBCCDD",
             "nrf 0 address AABBCCDDEEFF", "nrf 0 address AABBCCDDEX", "cc1101 address AABBCCDDEE"};
    for(size_t i=0;i<BZ_COUNT(bad3);i++) {
        CHECK(!execute(&h,bad3[i]));
    }
    CHECK(!execute(&h,repeat("cc1101 tx ",124,'A'))); // 62 bytes > FIFO packet bound.
    CHECK(!execute(&h,repeat("nrf 0 tx ",64,'A')));  // 32 bytes > length-prefixed bound.
    CHECK(execute(&h,repeat("cc1101 tx ",122,'A')));
    CHECK(execute(&h,"cc1101 rx 1") && contains(&h,repeat("RX ",122,'A')) && contains(&h,"RSSI=-47"));
    CHECK(!execute(&h,"cc1101 rx 1") && contains(&h,"timeout"));
    const char *bad2[]={"cc1101 rx 0", "cc1101 rx 5001", "cc1101 rx -1", "cc1101 rx 1 extra",
             "nrf 0 rx 0", "nrf 1 rx 4294967296", "nfc scan 0", "nfc scan 5001",
             "nfc scan 100 extra", "ir rx 0", "ir rx 5001", "ir rx 1 extra"};
    for(size_t i=0;i<BZ_COUNT(bad2);i++) CHECK(!execute(&h,bad2[i]));

    // Independent nRF instances only exchange packets when channel/address match.
    CHECK(execute(&h,"nrf 0 tx 0123ABCD"));
    CHECK(execute(&h,"nrf 1 rx 1") && contains(&h,"RX 0123ABCD"));
    CHECK(!execute(&h,"nrf 0 rx 1") && contains(&h,"timeout"));
    CHECK(execute(&h,"nrf 0 channel 41"));
    CHECK(execute(&h,"nrf 0 tx AABB"));
    CHECK(!execute(&h,"nrf 1 rx 1"));
    CHECK(execute(&h,"nrf 1 channel 41"));
    CHECK(execute(&h,"nrf 1 address 0102030405"));
    CHECK(execute(&h,"nrf 0 tx AABB"));
    CHECK(!execute(&h,"nrf 1 rx 1"));
    CHECK(execute(&h,"nrf 0 address 0102030405"));
    CHECK(execute(&h,repeat("nrf 1 tx ",62,'F')));
    CHECK(execute(&h,"nrf 0 rx 5000") && contains(&h,repeat("RX ",62,'F')));

    CHECK(execute(&h,"nfc scan 1") && contains(&h,"UID=04BAC001") && contains(&h,"ATQA=0004 SAK=08"));
    TypeATag absent = {0};
    h.device.tag_=absent;
    CHECK(!execute(&h,"nfc scan 1") && contains(&h,"no data"));
    TypeATag malformed = {0};
    malformed.uid_size = 11;
    h.device.tag_=malformed;
    CHECK(!execute(&h,"nfc scan 1") && contains(&h,"I/O failure"));

    CHECK(execute(&h,"ir tx 0x10 0xEF"));
    CHECK(execute(&h,"ir rx 1") && contains(&h,"standard address=0x0010 command=0xEF"));
    CHECK(!execute(&h,"ir rx 1") && contains(&h,"timeout"));
    CHECK(execute(&h,"ir tx 0x1234 0xAB extended"));
    CHECK(execute(&h,"ir rx 1") && contains(&h,"extended address=0x1234 command=0xAB"));
    const char *bad1[]={"ir tx 256 1", "ir tx 65536 1 extended", "ir tx 1 256", "ir tx 1 -1",
             "ir tx 1 1 unknown", "ir tx 1 1 extended extra", "ir tx 1", "ir unknown"};
    for(size_t i=0;i<BZ_COUNT(bad1);i++) CHECK(!execute(&h,bad1[i]));

    // Transmission is blocked at critical battery; hysteresis avoids rapid
    // toggling. Receiving/status remain available while charging is needed.
    h.device.battery_=3300;
    CHECK(execute(&h,"status") && contains(&h,"critical"));
    CHECK(!execute(&h,"cc1101 tx AA") && contains(&h,"battery critical"));
    CHECK(!execute(&h,"nrf 0 tx AA") && contains(&h,"battery critical"));
    CHECK(!execute(&h,"ir tx 1 1") && contains(&h,"battery critical"));
    CHECK(!execute(&h,"cc1101 rx 1") && contains(&h,"timeout"));
    h.device.battery_=3400;
    CHECK(!execute(&h,"ir tx 1 1"));
    h.device.battery_=3450;
    CHECK(execute(&h,"ir tx 1 1"));
    h.device.battery_=0;
    CHECK(execute(&h,"status") && contains(&h,"Battery=unknown"));

    CHECK(execute(&h,"cc1101 tx FF"));
    CHECK(!execute(&h,"sleep extra"));
    CHECK(!device_status(&h.device.device).sleeping);
    CHECK(execute(&h,"sleep"));
    CHECK(execute(&h,"status") && contains(&h,"standby"));
    CHECK(execute(&h,"help"));
    CHECK(!execute(&h,"cc1101 tx AA") && contains(&h,"standby"));
    CHECK(!execute(&h,"nfc scan 1") && contains(&h,"standby"));
    CHECK(execute(&h,"wake"));
    CHECK(!device_status(&h.device.device).sleeping);
    CHECK(!execute(&h,"cc1101 rx 1") && contains(&h,"timeout")); // Queues flushed on sleep.
    CHECK(!execute(&h,"ir rx 1") && contains(&h,"timeout"));
    CHECK(h.device.tuning_[1] == 41 && h.device.tuning_[2] == 41);
    printf("application tests passed\n");
}

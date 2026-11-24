#include "test_support.h"
#include "baconzero/handheld.h"
#include "baconzero/user_commands.h"
#include "sim_device.h"

static bool show(void *ctx,const Screen *screen){*(Screen*)ctx=*screen;return true;}
static bool has(const Screen *screen,const char *text){char all[SCREEN_ROWS*(SCREEN_COLUMNS+1)]={0};for(unsigned i=0;i<SCREEN_ROWS;i++)strcat(all,screen->lines[i]);return strstr(all,text)!=NULL;}
int main(void){
    SimDevice device;sim_device_init(&device);CommandExtension extensions=user_commands();
    Application app;application_init(&app,&device.device,&extensions);Screen last={0};Display display={&last,show};
    Handheld ui;handheld_init(&ui,&device.device,&app,display);handheld_begin(&ui);
    assert(has(&ui.screen_,"BACONZERO"));
    handheld_handle(&ui,ButtonEvent_select);assert(has(&ui.screen_,"RESULT"));handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_back);
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select);assert(has(&ui.screen_,"04BAC001"));handheld_handle(&ui,ButtonEvent_back);
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select); // CC menu.
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select); // Frequencies.
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select);assert(device.tuning_[0]==868350000);
    handheld_handle(&ui,ButtonEvent_back);handheld_handle(&ui,ButtonEvent_back); // Return CC menu.
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select);assert(has(&ui.screen_,"CONFIRM TRANSMIT"));
    Packet packet;assert(device_receive(&device.device,Radio_cc1101,&packet,1)==Result_timeout);
    handheld_handle(&ui,ButtonEvent_back);handheld_handle(&ui,ButtonEvent_select); // Reconfirm same item.
    handheld_handle(&ui,ButtonEvent_select);assert(device_receive(&device.device,Radio_cc1101,&packet,1)==Result_ok&&packet.size==5);
    handheld_handle(&ui,ButtonEvent_back);handheld_handle(&ui,ButtonEvent_back); // Root, index zero.
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select); // NRF0.
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select); // Channel.
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select);assert(device.tuning_[1]==41);
    handheld_handle(&ui,ButtonEvent_back);handheld_handle(&ui,ButtonEvent_back);
    for(unsigned i=0;i<5;++i){handheld_handle(&ui,ButtonEvent_next);}handheld_handle(&ui,ButtonEvent_select); // IR.
    IrSignal signal;assert(encode_nec(&(NecFrame){0x1234,0xAB,true,false},&signal)==IrStatus_ok);
    assert(device_ir_transmit(&device.device,&signal)==Result_ok);
    handheld_handle(&ui,ButtonEvent_select);assert(has(&ui.screen_,"NEC learned"));handheld_handle(&ui,ButtonEvent_back);
    handheld_handle(&ui,ButtonEvent_next);handheld_handle(&ui,ButtonEvent_select);assert(has(&ui.screen_,"CONFIRM"));handheld_handle(&ui,ButtonEvent_select);
    IrSignal received;assert(device_ir_receive(&device.device,&received,1)==Result_ok);
    NecFrame frame;assert(decode_nec(received.pulses,received.count,&frame,NecDecodeMode_automatic,25)==IrStatus_ok&&frame.address==0x1234&&frame.command==0xab);
    handheld_handle(&ui,ButtonEvent_back);device.battery_=3300;handheld_handle(&ui,ButtonEvent_select);handheld_handle(&ui,ButtonEvent_select);
    assert(has(&ui.screen_,"battery critical"));assert(device_ir_receive(&device.device,&received,1)==Result_timeout);
    handheld_command(&ui,"sleep",NULL);assert(device_status(&device.device).sleeping&&has(&ui.screen_,"SELECT to wake"));
    handheld_handle(&ui,ButtonEvent_select);assert(!device_status(&device.device).sleeping);
    handheld_command(&ui,"hello",NULL);assert(has(&ui.screen_,"Hello from your app!"));
    handheld_handle(&ui,ButtonEvent_back);handheld_handle(&ui,ButtonEvent_back);handheld_handle(&ui,ButtonEvent_previous);handheld_handle(&ui,ButtonEvent_select);handheld_handle(&ui,ButtonEvent_select);
    assert(has(&ui.screen_,"Hello from your app!")); // User apps entry invokes extension.
    printf("handheld tests passed\n");
}

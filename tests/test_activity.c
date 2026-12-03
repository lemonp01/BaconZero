#include "baconzero/application.h"
#include "baconzero/handheld.h"
#include "sim_device.h"
#include "test_support.h"

static bool show(void *ctx,const Screen *screen){*(Screen*)ctx=*screen;return true;}
static Result forbidden_tx(void *ctx,Radio radio,const uint8_t *data,size_t size){
    (void)ctx;(void)radio;(void)data;(void)size;assert(false);return Result_io;
}
static Result malformed(void *ctx,Radio radio,uint8_t samples,ActivityScan *scan){
    (void)ctx;(void)radio;*scan=(ActivityScan){.samples=samples};scan->hits[0]=samples+1;return Result_ok;
}
static Result wrong_count(void *ctx,Radio radio,uint8_t samples,ActivityScan *scan){
    (void)ctx;(void)radio;*scan=(ActivityScan){.samples=(uint8_t)(samples-1)};return Result_ok;
}
static bool execute(Application *app,Capture *capture,const char *command){
    capture->text[0]=0;Output out={capture,capture_write};return application_execute(app,command,&out);
}
static void test_commands(void){
    SimDevice device;sim_device_init(&device);device.device.transmit=forbidden_tx;
    Application app;application_init(&app,&device.device,NULL);Capture capture={0};
    memset(device.activity_percent_,0,sizeof(device.activity_percent_));
    for(unsigned ch=0;ch<4;ch++)device.activity_percent_[0][ch]=100;
    device.tuning_[1]=91;device.tuning_[2]=77;
    assert(execute(&app,&capture,"activity 0"));
    assert(strstr(capture.text,"ACTIVITY NRF0 RX ONLY\nSIMULATED / NO RF\n"));
    assert(strstr(capture.text,"8 samples/channel\n"));
    assert(strstr(capture.text,"2400-2403 100% ######\n"));
    assert(strstr(capture.text,"2480-2483   0% ......\n"));
    assert(device.tuning_[1]==91&&device.tuning_[2]==77&&!device.counts_[1]&&!device.counts_[2]);
    assert(execute(&app,&capture,"activity 1 16"));
    assert(strstr(capture.text,"ACTIVITY NRF1")&&strstr(capture.text,"2400-2403   0% ......\n"));
    device.activity_percent_[1][83]=100;
    assert(execute(&app,&capture,"activity 1 1"));
    assert(strstr(capture.text,"2480-2483  25% ##....\n"));
    const char *bad[]={"activity","activity 2","activity -1","activity 0 0","activity 0 17",
        "activity 0 -1","activity 0 x","activity 0 4294967296","activity 0 8 extra"};
    for(unsigned i=0;i<BZ_COUNT(bad);i++)assert(!execute(&app,&capture,bad[i]));
    device.battery_=3300;assert(execute(&app,&capture,"activity 0 1")); // RX allowed at critical battery.
    assert(execute(&app,&capture,"sleep"));assert(!execute(&app,&capture,"activity 0"));
    assert(strstr(capture.text,"standby"));assert(execute(&app,&capture,"wake"));
    ActivityScan scan;
    assert(device_activity(&device.device,Radio_cc1101,8,&scan)==Result_invalid_argument&&!scan.samples);
    assert(device_activity(&device.device,Radio_nrf0,8,NULL)==Result_invalid_argument);
    device.device.activity=NULL;assert(!execute(&app,&capture,"activity 0"));assert(strstr(capture.text,"unavailable"));
    device.device.activity=malformed;assert(!execute(&app,&capture,"activity 0"));assert(strstr(capture.text,"I/O failure"));
    device.device.activity=wrong_count;assert(!execute(&app,&capture,"activity 0"));
}
static void test_menu(void){
    for(unsigned radio=0;radio<2;radio++){
        SimDevice device;sim_device_init(&device);device.device.transmit=forbidden_tx;
        Application app;application_init(&app,&device.device,NULL);Screen last={0};
        Handheld ui;handheld_init(&ui,&device.device,&app,(Display){&last,show});handheld_begin(&ui);
        for(unsigned i=0;i<3+radio;i++)handheld_handle(&ui,ButtonEvent_next);
        handheld_handle(&ui,ButtonEvent_select);
        for(unsigned i=0;i<3;i++)handheld_handle(&ui,ButtonEvent_next);
        assert(strstr(last.lines[4],"2.4GHz activity"));
        handheld_handle(&ui,ButtonEvent_select);
        assert(ui.view_==View_result&&!ui.log_truncated_); // No transmit confirmation.
        assert(strstr(last.lines[1],radio?"NRF1":"NRF0"));
        assert(strstr(last.lines[2],"SIMULATED"));
        for(unsigned i=0;i<30;i++)handheld_handle(&ui,ButtonEvent_next);
        bool found=false;for(unsigned row=0;row<SCREEN_ROWS;row++)if(strstr(last.lines[row],"2480-2483"))found=true;
        assert(found);handheld_handle(&ui,ButtonEvent_select);assert(ui.view_==View_menu);
        handheld_handle(&ui,ButtonEvent_select);assert(ui.view_==View_result&&!ui.log_truncated_);
        handheld_handle(&ui,ButtonEvent_back);assert(ui.view_==View_menu);
    }
}
int main(void){test_commands();test_menu();puts("activity monitor tests passed");}

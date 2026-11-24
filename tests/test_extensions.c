#include "baconzero/application.h"
#include "baconzero/user_commands.h"
#include "sim_device.h"
#include "../examples/wifi_reader/wifi_commands.h"
#include "test_support.h"
#include "../examples/function_template/my_app.h"
typedef struct {unsigned calls;bool overflow;Result result;} Scanner;
static Result scan(void *ctx,WifiNetwork *networks,size_t capacity,size_t *count,uint32_t ms){
 Scanner *s=ctx;++s->calls;assert(capacity==16&&ms==5000);*count=s->overflow?17:1;
 memcpy(networks[0].ssid,"Lab\033WiFi",9);networks[0].rssi_dbm=-52;networks[0].channel=6;return s->result;
}
int main(void){
 SimDevice device;sim_device_init(&device);Capture capture={0};Output out={&capture,capture_write};
 CommandExtension hello=user_commands();Application app;application_init(&app,&device.device,&hello);
 assert(application_execute(&app,"hello",&out));assert(strstr(capture.text,"Hello from your app!"));
 assert(!application_execute(&app,"hello extra",&out));assert(!application_execute(&app,"unknown",&out));
 Scanner scanner={0};WifiCommands state;CommandExtension wifi=wifi_commands(&state,(WifiScanner){&scanner,scan});
 application_init(&app,&device.device,&wifi);capture.text[0]=0;
 assert(application_execute(&app,"wifi scan",&out));assert(strstr(capture.text,"Lab?WiFi"));
 assert(!application_execute(&app,"wifi scan extra",&out)&&scanner.calls==1);
 scanner.overflow=true;assert(!application_execute(&app,"wifi scan",&out));
 assert(application_execute(&app,"sleep",&out));assert(!application_execute(&app,"wifi scan",&out)&&scanner.calls==2);
 assert(application_execute(&app,"wake",&out));scanner.overflow=false;scanner.result=Result_unavailable;capture.text[0]=0;
 assert(!application_execute(&app,"wifi scan",&out));assert(strstr(capture.text,"device unavailable"));
 scanner.result=Result_timeout;capture.text[0]=0;assert(!application_execute(&app,"wifi scan",&out));assert(strstr(capture.text,"timeout"));
 MyApp template_state;CommandExtension template=my_app_init(&template_state);
 application_init(&app,&device.device,&template);capture.text[0]=0;
 assert(application_execute(&app,"myapp",&out)&&template_state.calls==1);
 assert(strstr(capture.text,"My app call 1"));
 assert(!application_execute(&app,"myapp extra",&out)&&template_state.calls==1);
 assert(application_execute(&app,"sleep",&out));
 assert(!application_execute(&app,"myapp",&out)&&template_state.calls==1);
 puts("extension tests passed");
}

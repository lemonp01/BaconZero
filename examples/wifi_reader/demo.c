#include "wifi_commands.h"
#include "baconzero/application.h"
#include "sim_device.h"
#include <stdio.h>
static Result scan(void *ctx,WifiNetwork *networks,size_t capacity,size_t *count,uint32_t timeout_ms){
 (void)ctx;(void)timeout_ms;*count=0;if(!capacity)return Result_overflow;
 snprintf(networks[0].ssid,sizeof(networks[0].ssid),"SIMULATED-LAB");networks[0].rssi_dbm=-52;networks[0].channel=6;*count=1;return Result_ok;
}
static void print(void *ctx,const char *text){(void)ctx;fputs(text,stdout);}
int main(void){
 puts("SIMULATED Wi-Fi extension example: no wireless hardware I/O.");
 SimDevice device;sim_device_init(&device);WifiCommands state;
 CommandExtension extension=wifi_commands(&state,(WifiScanner){NULL,scan});
 Application app;application_init(&app,&device.device,&extension);Output out={NULL,print};
 return application_execute(&app,"wifi scan",&out)?0:1;
}

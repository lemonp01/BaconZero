#include "wifi_commands.h"
#include <stdio.h>
#include <string.h>
static ExtensionResult execute(void *context,size_t argc,const char *const *argv,Device *device,Output *out){
 (void)device;WifiCommands *self=context;
 if(!argc||strcmp(argv[0],"wifi"))return ExtensionResult_not_handled;
 if(argc!=2||strcmp(argv[1],"scan")){output_write(out,"ERROR usage: wifi scan\n");return ExtensionResult_error;}
 WifiNetwork networks[16]={0};size_t count=0;
 Result result=self->scanner.scan?self->scanner.scan(self->scanner.context,networks,BZ_COUNT(networks),&count,5000):Result_unavailable;
 if(result!=Result_ok||count>BZ_COUNT(networks)){
  output_write(out,"ERROR Wi-Fi: ");output_write(out,result_name(count>BZ_COUNT(networks)?Result_overflow:result));output_write(out,"\n");return ExtensionResult_error;
 }
 if(!count)output_write(out,"No networks found\n");
 for(size_t i=0;i<count;i++){
  WifiNetwork *network=&networks[i];network->ssid[32]=0;
  for(size_t j=0;network->ssid[j];j++)if(network->ssid[j]<' '||network->ssid[j]>'~')network->ssid[j]='?';
  if(network->rssi_dbm>0||network->rssi_dbm<-127||network->channel<1||network->channel>233){output_write(out,"ERROR malformed Wi-Fi result\n");return ExtensionResult_error;}
  output_write(out,network->ssid[0]?network->ssid:"<hidden>");output_write(out,"\n");
  char details[48];snprintf(details,sizeof(details),"%d dBm / channel %u\n",network->rssi_dbm,network->channel);output_write(out,details);
 }
 return ExtensionResult_ok;
}
static void help(void *ctx,Output *out){(void)ctx;output_write(out,"  wifi scan - requires external Wi-Fi scanner\n");}
CommandExtension wifi_commands(WifiCommands *state,WifiScanner scanner){state->scanner=scanner;return (CommandExtension){state,execute,help};}

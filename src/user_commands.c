#include "baconzero/user_commands.h"
#include <stdio.h>
#include <string.h>
static ExtensionResult execute(void *context,size_t argc,const char *const *argv,Device *device,Output *out){
 (void)context;
 if(!argc||strcmp(argv[0],"hello"))return ExtensionResult_not_handled;
 if(argc!=1){output_write(out,"ERROR usage: hello\n");return ExtensionResult_error;}
 output_write(out,"Hello from your app!\n");output_write(out,device_name(device));output_write(out,"\n");
 char text[48];snprintf(text,sizeof(text),"Uptime: %llu ms\n",(unsigned long long)device_uptime_ms(device));
 output_write(out,text);return ExtensionResult_ok;
}
static void help(void *context,Output *out){(void)context;output_write(out,"  hello - developer extension example\n");}
CommandExtension user_commands(void){return (CommandExtension){NULL,execute,help};}

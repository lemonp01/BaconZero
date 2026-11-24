#include "baconzero/application.h"
#include "baconzero/handheld.h"
#include "baconzero/user_commands.h"
#include "sim_device.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void console_write(void *context,const char *text){(void)context;fputs(text,stdout);}
static bool text_show(void *context,const Screen *screen){
 (void)context;puts("+---------------------+");
 for(unsigned i=0;i<SCREEN_ROWS;i++)printf("|%-21s|\n",screen->lines[i]);
 puts("+---------------------+");return true;
}
static int nibble(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
static bool sim_command(const char *line,SimDevice *device){
 char op[32],arg[64],extra;
 if(sscanf(line,"sim %31s %63s %c",op,arg,&extra)==2){
  if(!strcmp(op,"battery")&&arg[0]!='-'){
   char *end;unsigned long mv=strtoul(arg,&end,10);
   if(*arg&&!*end&&mv<=65535){device->battery_=(uint16_t)mv;puts("OK");return true;}
  }
  if(!strcmp(op,"tag")){
   TypeATag tag={0};size_t n=strlen(arg);
   if(!strcmp(arg,"none")){device->tag_=tag;puts("OK");return true;}
   if(n==8||n==14||n==20){
    tag.uid_size=(uint8_t)(n/2);tag.atqa=4;tag.sak=8;
    for(size_t i=0;i<n/2;i++){
     int a=nibble(arg[i*2]),b=nibble(arg[i*2+1]);
     if(a<0||b<0){puts("ERROR invalid UID");return false;}
     tag.uid[i]=(uint8_t)((a<<4)|b);
    }
    device->tag_=tag;puts("OK");return true;
   }
  }
 }
 puts("ERROR simulator commands: sim battery <mV> | sim tag <UID hex|none>");return false;
}
int main(int argc,char **argv){
 FILE *input=stdin;bool script=false,ui=false,success=true;
 if(argc==3&&!strcmp(argv[1],"--script")){
  input=fopen(argv[2],"rb");if(!input){fputs("Cannot open script\n",stderr);return 2;}script=true;
 }else if(argc==2&&!strcmp(argv[1],"--ui"))ui=true;
 else if(argc!=1){fputs("Usage: baconzero [--script FILE | --ui]\n",stderr);return 2;}
 SimDevice device;sim_device_init(&device);CommandExtension extension=user_commands();
 Application app;application_init(&app,&device.device,&extension);
 Output console={NULL,console_write};Display display={NULL,text_show};Handheld handheld;
 handheld_init(&handheld,&device.device,&app,display);
 if(ui){puts("Handheld simulator: prev, next, select, back, quit. Other lines run console commands.");handheld_begin(&handheld);}
 if(!script)puts("BaconZero v1 desktop simulator. Type help or quit.\nSimulator: sim battery <mV>, sim tag <UID hex|none>.");
 for(;;){
  char line[APPLICATION_MAX_LINE+2];size_t n=0;bool overflow=false,invalid=false;int c;
  while((c=fgetc(input))!=EOF&&c!='\n'){
   if(c==0)invalid=true;
   if(n<sizeof(line)-1)line[n++]=(char)c;else overflow=true;
  }
  if(c==EOF&&!n&&!overflow)break;
  if(n&&line[n-1]=='\r')--n;
  line[n]=0;
  if(overflow||n>APPLICATION_MAX_LINE){puts("ERROR command too long");success=false;continue;}
  if(invalid){puts("ERROR invalid byte; line discarded");success=false;continue;}
  char *start=line;while(*start==' '||*start=='\t')start++;
  if(!*start||*start=='#')continue;
  if(!strcmp(start,"quit")||!strcmp(start,"exit"))break;
  if(script)printf("> %s\n",start);
  if(ui){
   if(!strcmp(start,"prev"))handheld_handle(&handheld,ButtonEvent_previous);
   else if(!strcmp(start,"next"))handheld_handle(&handheld,ButtonEvent_next);
   else if(!strcmp(start,"select"))handheld_handle(&handheld,ButtonEvent_select);
   else if(!strcmp(start,"back"))handheld_handle(&handheld,ButtonEvent_back);
   else if(!strncmp(start,"sim ",4))success=sim_command(start,&device)&&success;
   else handheld_command(&handheld,start,&console);
  }else{
   bool ok=!strncmp(start,"sim ",4)?sim_command(start,&device):application_execute(&app,start,&console);
   success=ok&&success;
  }
 }
 if(ferror(input)){fputs("Cannot read input\n",stderr);success=false;}
 if(script)fclose(input);
 return success?0:1;
}

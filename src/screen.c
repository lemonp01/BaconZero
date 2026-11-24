#include "baconzero/screen.h"
#include <string.h>
void screen_set(Screen *self,size_t row,const char *text){
 if(row>=SCREEN_ROWS)return;
 memset(self->lines[row],0,sizeof(self->lines[row]));
 if(!text)return;
 for(size_t i=0;i<SCREEN_COLUMNS&&text[i];++i)self->lines[row][i]=text[i];
}

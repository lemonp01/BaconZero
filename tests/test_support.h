#pragma once
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define CHECK assert
typedef struct {char text[8192];} Capture;
static inline void capture_write(void *context,const char *text){
 Capture *c=context;size_t used=strlen(c->text),n=strlen(text);
 assert(used+n<sizeof(c->text));memcpy(c->text+used,text,n+1);
}

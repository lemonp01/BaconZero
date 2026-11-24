#pragma once
#include "baconzero/common.h"
typedef enum { ButtonEvent_none, ButtonEvent_previous, ButtonEvent_next, ButtonEvent_select, ButtonEvent_back } ButtonEvent;

typedef struct {uint8_t candidate_,stable_;uint32_t changed_,selected_at_;bool selecting_,held_;} Buttons;
/* Zero initialize/reset; input mask prev=1,next=2,select=4; hold Select=Back. */
ButtonEvent buttons_sample(Buttons*,uint8_t pressed,uint32_t now_ms);

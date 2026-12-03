#include <stdio.h>
#include <string.h>
#include "baconzero/handheld.h"

typedef enum {Action_command,Action_submenu,Action_back,Action_channel0,Action_channel1,Action_learn,Action_replay} Action;
typedef struct { const char* label; const char* command; Action action; unsigned submenu; bool confirm; } Item;
// Add apps here; command strings share Application's parser and battery policy.
static const Item root[]={
    {"Status","status",Action_command,0,false},
    {"NFC scan","nfc scan 1000",Action_command,0,false},
    {"CC1101 radio",NULL,Action_submenu,1,false},
    {"nRF24 radio 0",NULL,Action_submenu,2,false},
    {"nRF24 radio 1",NULL,Action_submenu,3,false},
    {"Infrared",NULL,Action_submenu,4,false},
    {"Power",NULL,Action_submenu,5,false},
    {"User apps",NULL,Action_submenu,6,false}
};
static const Item cc[]={
    {"Receive 1 second","cc1101 rx 1000",Action_command,0,false},
    {"Frequency presets",NULL,Action_submenu,7,false},
    {"Send test BACON","cc1101 tx 4241434F4E",Action_command,0,true},
    {"Back",NULL,Action_back,0,false}
};
static const Item nrf0[]={
    {"Receive 1 second","nrf 0 rx 1000",Action_command,0,false},
    {"Set channel",NULL,Action_channel0,0,false},
    {"Send test BACON","nrf 0 tx 4241434F4E",Action_command,0,true},
    {"2.4GHz activity","activity 0",Action_command,0,false},
    {"Back",NULL,Action_back,0,false}
};
static const Item nrf1[]={
    {"Receive 1 second","nrf 1 rx 1000",Action_command,0,false},
    {"Set channel",NULL,Action_channel1,0,false},
    {"Send test BACON","nrf 1 tx 4241434F4E",Action_command,0,true},
    {"2.4GHz activity","activity 1",Action_command,0,false},
    {"Back",NULL,Action_back,0,false}
};
static const Item ir[]={
    {"Learn NEC remote",NULL,Action_learn,0,false},
    {"Replay learned NEC",NULL,Action_replay,0,true},
    {"Send NEC 10 / 20","ir tx 0x10 0x20",Action_command,0,true},
    {"Back",NULL,Action_back,0,false}
};
static const Item power[]={
    {"Battery / status","status",Action_command,0,false},
    {"Sleep","sleep",Action_command,0,false},
    {"Wake / re-probe","wake",Action_command,0,false},
    {"Back",NULL,Action_back,0,false}
};
static const Item apps[]={
    {"Hello example","hello",Action_command,0,false},
    {"Back",NULL,Action_back,0,false}
};
static const Item frequencies[]={
    {"315.00 MHz","cc1101 freq 315000000",Action_command,0,false},
    {"433.92 MHz","cc1101 freq 433920000",Action_command,0,false},
    {"868.35 MHz","cc1101 freq 868350000",Action_command,0,false},
    {"915.00 MHz","cc1101 freq 915000000",Action_command,0,false},
    {"Back",NULL,Action_back,0,false}
};
typedef struct { const char* title; const Item* items; unsigned count; unsigned parent; } Menu;
static const Menu menus[]={
    {"BACONZERO",root,BZ_COUNT(root),0},{"CC1101",cc,BZ_COUNT(cc),0},
    {"NRF24 RADIO 0",nrf0,BZ_COUNT(nrf0),0},{"NRF24 RADIO 1",nrf1,BZ_COUNT(nrf1),0},
    {"INFRARED",ir,BZ_COUNT(ir),0},{"POWER",power,BZ_COUNT(power),0},
    {"USER APPS",apps,BZ_COUNT(apps),0},{"CC1101 FREQUENCY",frequencies,BZ_COUNT(frequencies),1}
};
static void handheld_open(Handheld *self, unsigned menu);
static void handheld_clear_log(Handheld *self);
static void handheld_write(Handheld *self, const char* text);
static void handheld_busy(Handheld *self, const char* label);
static void handheld_learn_ir(Handheld *self);
static void handheld_render(Handheld *self);
static void handheld_capture(void *context,const char *text){handheld_write(context,text);}
void handheld_begin(Handheld *self) { handheld_open(self, 0); }
static void handheld_open(Handheld *self, unsigned menu) { self->menu_=menu;self->selection_=0;self->view_=View_menu;handheld_render(self); }
static void handheld_clear_log(Handheld *self) {
    memset(self->log_,0,sizeof(self->log_));
    self->log_row_=self->log_col_=self->scroll_=0;self->log_truncated_=false;
}
static void handheld_write(Handheld *self, const char* text) {
    if (self->mirror_) output_write(self->mirror_,text);
    while (*text) {
        const char c=*text++;
        if (c=='\r') continue;
        if (self->log_row_>=BZ_COUNT(self->log_)) { self->log_truncated_=true;continue; }
        if (c=='\n') { ++self->log_row_;self->log_col_=0;continue; }
        if (self->log_col_==SCREEN_COLUMNS) {++self->log_row_;self->log_col_=0;}
        if (self->log_row_>=BZ_COUNT(self->log_)) {self->log_truncated_=true;continue;}
        self->log_[self->log_row_][self->log_col_++]=(c>=' '&&c<='~')?c:'?';
    }
}
static void handheld_busy(Handheld *self, const char* label) {
    self->screen_=(Screen){0};screen_set(&self->screen_, 0,"BACONZERO - WORKING");screen_set(&self->screen_, 2,label);
    screen_set(&self->screen_, 4,"Please wait...");screen_set(&self->screen_, 6,"Finite timeout active");
    (void)display_show(&self->display_, &self->screen_);
}
void handheld_command(Handheld *self, const char* line, Output* mirror) {
    handheld_busy(self, line);handheld_clear_log(self);self->mirror_=mirror;
    Output capture={self,handheld_capture};
    (void)application_execute(self->application_,line,&capture);
    self->mirror_=NULL;self->view_=View_result;handheld_render(self);
}
static void handheld_learn_ir(Handheld *self) {
    handheld_busy(self, "Aim remote; press key");handheld_clear_log(self);
    IrSignal signal = {0};NecFrame frame = {0};
    const Result result=device_ir_receive(self->device_, &signal,2000);
    if(result!=Result_ok){handheld_write(self, "IR learn: ");handheld_write(self, result_name(result));handheld_write(self, "\n");}
    else if(decode_nec(signal.pulses,signal.count,&frame,NecDecodeMode_automatic,25)!=IrStatus_ok)handheld_write(self, "Not a valid NEC frame\n");
    else if(frame.repeat)handheld_write(self, "Repeat only. Press a\nnew key to learn.\n");
    else {
        snprintf(self->learned_command_,BZ_COUNT(self->learned_command_),"ir tx %u %u%s",
            (unsigned)(frame.address),(unsigned)(frame.command),frame.extended?" extended":"");
        char text[96];snprintf(text,sizeof(text),"NEC learned in RAM\nAddress: 0x%04X\nCommand: 0x%02X\n%s\n",
            (unsigned)(frame.address),(unsigned)(frame.command),frame.extended?"Extended address":"Standard address");
        handheld_write(self, text);
    }
    self->view_=View_result;handheld_render(self);
}
void handheld_handle(Handheld *self, ButtonEvent event) {
    if(event==ButtonEvent_none)return;
    if(device_status(self->device_).sleeping) {
        if(event==ButtonEvent_select)handheld_command(self, "wake", NULL);
        else handheld_render(self);
        return;
    }
    if(event==ButtonEvent_back) {
        if(self->view_!=View_menu){self->view_=View_menu;handheld_render(self);}
        else handheld_open(self, menus[self->menu_].parent);
        return;
    }
    if(self->view_==View_confirm) {
        if(event==ButtonEvent_select)handheld_command(self, self->pending_, NULL);
        else {self->view_=View_menu;handheld_render(self);} // Navigation cancels, never transmits.
        return;
    }
    if(self->view_==View_result) {
        if(event==ButtonEvent_select){self->view_=View_menu;handheld_render(self);return;}
        if(event==ButtonEvent_previous && self->scroll_)--self->scroll_;
        if(event==ButtonEvent_next && self->scroll_+6<BZ_COUNT(self->log_) && self->scroll_+6<=self->log_row_)++self->scroll_;
        handheld_render(self);return;
    }
    if(self->view_==View_channel) {
        if(event==ButtonEvent_previous)self->channel_value_=self->channel_value_?self->channel_value_-1:125;
        if(event==ButtonEvent_next)self->channel_value_=(self->channel_value_+1)%126;
        if(event==ButtonEvent_select) {
            char line[32];snprintf(line,sizeof(line),"nrf %u channel %u",self->channel_radio_,self->channel_value_);
            handheld_command(self, line, NULL);return;
        }
        handheld_render(self);return;
    }
    const Menu *menu=&menus[self->menu_];
    if(event==ButtonEvent_previous)self->selection_=self->selection_?self->selection_-1:menu->count-1;
    else if(event==ButtonEvent_next)self->selection_=(self->selection_+1)%menu->count;
    else if(event==ButtonEvent_select) {
        const Item *item=&menu->items[self->selection_];
        switch(item->action) {
            case Action_submenu:handheld_open(self, item->submenu);return;
            case Action_back:handheld_open(self, menu->parent);return;
            case Action_channel0:case Action_channel1:
                self->channel_radio_=item->action==Action_channel0?0:1;
                self->channel_value_=40;self->view_=View_channel;break;
            case Action_learn:handheld_learn_ir(self);return;
            case Action_replay:
                if(!self->learned_command_[0]){handheld_clear_log(self);handheld_write(self, "Learn a NEC key first\n");self->view_=View_result;break;}
                self->pending_=self->learned_command_;self->view_=View_confirm;break;
            case Action_command:
                if(item->confirm){self->pending_=item->command;self->view_=View_confirm;}
                else {handheld_command(self, item->command, NULL);return;}
                break;
        }
    }
    handheld_render(self);
}
static void handheld_render(Handheld *self) {
    self->screen_=(Screen){0};
    if(device_status(self->device_).sleeping) {
        screen_set(&self->screen_, 0,"BACONZERO - STANDBY");
        screen_set(&self->screen_, 2,"Peripherals sleeping");screen_set(&self->screen_, 4,"SELECT to wake");
        if(self->log_[0][0])screen_set(&self->screen_, 6,self->log_[0]);
    } else if(self->view_==View_confirm) {
        screen_set(&self->screen_, 0,"CONFIRM TRANSMIT");screen_set(&self->screen_, 2,self->pending_);
        screen_set(&self->screen_, 4,"SELECT: send once");screen_set(&self->screen_, 5,"PREV/NEXT: cancel");screen_set(&self->screen_, 7,"HOLD SELECT: back");
    } else if(self->view_==View_channel) {
        screen_set(&self->screen_, 0,"SET NRF24 CHANNEL");char text[32];
        snprintf(text,sizeof(text),"New channel: %u",self->channel_value_);screen_set(&self->screen_, 2,text);
        screen_set(&self->screen_, 4,"PREV/NEXT: change");screen_set(&self->screen_, 5,"SELECT: apply");screen_set(&self->screen_, 7,"HOLD SELECT: cancel");
    } else if(self->view_==View_result) {
        screen_set(&self->screen_, 0,self->log_truncated_?"RESULT (TRUNCATED)":"RESULT");
        for(unsigned i=0;i<6 && self->scroll_+i<BZ_COUNT(self->log_);++i)screen_set(&self->screen_, i+1,self->log_[self->scroll_+i]);
        screen_set(&self->screen_, 7,"SCROLL / SELECT: back");
    } else {
        const Menu *menu=&menus[self->menu_];screen_set(&self->screen_, 0,menu->title);
        const unsigned first=self->selection_>=6?self->selection_-5:0;
        for(unsigned row=0;row<6 && first+row<menu->count;++row) {
            char text[24];snprintf(text,sizeof(text),"%c %.19s",first+row==self->selection_?'>':' ',menu->items[first+row].label);
            screen_set(&self->screen_, row+1,text);
        }
        screen_set(&self->screen_, 7,"SELECT / HOLD: back");
    }
    (void)display_show(&self->display_, &self->screen_);
}

void handheld_init(Handheld *self,Device *device,Application *app,Display display){*self=(Handheld){0};self->device_=device;self->application_=app;self->display_=display;}

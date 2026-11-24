#include "baconzero/buttons.h"

ButtonEvent buttons_sample(Buttons *self, uint8_t pressed, uint32_t now) {
    if (pressed != self->candidate_) { self->candidate_ = pressed; self->changed_ = now; }
    if (self->candidate_ != self->stable_ && (uint32_t)(now - self->changed_) >= 30) {
        const uint8_t old = self->stable_;
        self->stable_ = self->candidate_;
        if (old == 4 && self->stable_ == 0 && self->selecting_) {
            self->selecting_ = false;
            if (!self->held_) return ButtonEvent_select;
        } else if (self->stable_ == 4) {
            self->selecting_ = true; self->held_ = false; self->selected_at_ = now;
        } else {
            self->selecting_ = false;
            if (self->stable_ == 1) return ButtonEvent_previous;
            if (self->stable_ == 2) return ButtonEvent_next;
        }
    }
    if (self->stable_ == 4 && self->candidate_ == 4 && self->selecting_ && !self->held_ &&
        (uint32_t)(now - self->selected_at_) >= 700) {
        self->held_ = true; return ButtonEvent_back;
    }
    return ButtonEvent_none;
}

#include "test_support.h"
#include "baconzero/buttons.h"

int main(void) {
    Buttons b={0};
    assert(buttons_sample(&b,2,0)==ButtonEvent_none);
    assert(buttons_sample(&b,0,5)==ButtonEvent_none);
    assert(buttons_sample(&b,2,10)==ButtonEvent_none);
    assert(buttons_sample(&b,2,39)==ButtonEvent_none);
    assert(buttons_sample(&b,2,40)==ButtonEvent_next);
    assert(buttons_sample(&b,2,1000)==ButtonEvent_none); // No held repeat.
    b=(Buttons){0};
    buttons_sample(&b,4,0);assert(buttons_sample(&b,4,30)==ButtonEvent_none);
    buttons_sample(&b,0,100);assert(buttons_sample(&b,0,130)==ButtonEvent_select);
    assert(buttons_sample(&b,0,1000)==ButtonEvent_none);
    b=(Buttons){0};buttons_sample(&b,4,0);buttons_sample(&b,4,30);
    assert(buttons_sample(&b,4,729)==ButtonEvent_none);
    assert(buttons_sample(&b,4,730)==ButtonEvent_back);
    assert(buttons_sample(&b,4,900)==ButtonEvent_none);
    buttons_sample(&b,0,901);assert(buttons_sample(&b,0,931)==ButtonEvent_none);
    b=(Buttons){0};buttons_sample(&b,4,0);buttons_sample(&b,4,30);
    buttons_sample(&b,6,50);assert(buttons_sample(&b,6,80)==ButtonEvent_none);
    buttons_sample(&b,0,100);assert(buttons_sample(&b,0,130)==ButtonEvent_none);
    b=(Buttons){0};buttons_sample(&b,1,0xfffffff0U);
    assert(buttons_sample(&b,1,15)==ButtonEvent_previous); // uint32 rollover.
    printf("button tests passed\n");
}

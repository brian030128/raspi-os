#include "timer.h"
#include <stdint.h>
#include "utils.h"
#include "printf.h"

#define CORE0_TIMER_IRQ_CTRL 0x40000040

static uint64_t core_timer_freq;



void core_timer_el0_init(){
    asm volatile("mrs %0, cntfrq_el0" : "=r"(core_timer_freq));
    core_timer_freq &= 0xffffffff;
    asm volatile("msr cntp_ctl_el0, %0" : : "r"(0UL));
    core_timer_el0_enable();
}


void core_timer_el0_enable(void) {
    asm volatile(
        "mov x0, #2\n\t"
        "ldr x1, =%0\n\t"
        "str w0, [x1]\n\t"
        : // no output operands
        : "i"(CORE0_TIMER_IRQ_CTRL)  // input operand
        : "x0", "x1"  // clobbered registers
    );
    return;
}


void core_timer_el0_disable() {
    asm volatile(
      "mov x0, #0\n\t"
      "ldr x1, =%0\n\t"
      "str w0, [x1]\n\t"
      : // no output operands
      : "i"(CORE0_TIMER_IRQ_CTRL)  // input operand
      : "x0", "x1"  // clobbered registers
    );
   return;
}



void timer_arm(uint32_t seconds) {
    asm volatile("msr cntp_tval_el0, %0" :: "r"(seconds * core_timer_freq));
    asm volatile("msr cntp_ctl_el0, %0"  :: "r"(1UL));  
}

void timer_disarm(void) {
    asm volatile("msr cntp_ctl_el0, %0"  :: "r"(0UL));
}


void core_timer_handler() {
    printf("Core timer waked up!");
    timer_disarm();
    return;
}



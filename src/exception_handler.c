#include <exceptions.h>
#include <stdio.h>
#include <timer.h>

#include "printf.h"
#include "utils.h"
#include "peripherals/irq.h"


void core_timer_handler();

void default_exception_handler(){
    uint64_t spsr_el1, elr_el1, esr_el1;
    asm volatile (
        "mrs %0, spsr_el1\n\t"   // Move the current physical count into cntpct
        "mrs %1, elr_el1\n\t"   // Move the counter frequency into cntfrq
        "mrs %2, esr_el1\n\t"
        : "=r" (spsr_el1), "=r" (elr_el1), "=r" (esr_el1)  // Output operands
        :                           // No input operands
        :                           // No clobbers
    );
    printf("values: %x %x %x\n", spsr_el1, elr_el1, esr_el1);
}

void irq_router() {

    //put32(DISABLE_BASIC_IRQS, 1);
    const int src = get32(CORE_IRQ_SOURCE);
    switch (src) {
        case 2:
            core_timer_handler();
        break;
        default: ;
    }
    //put32(ENABLE_BASIC_IRQS, 1);
}




#include "arch/systick.h"

void systick_init(int clock_freq) {
    STK_CSR |= (BIT(2) | BIT(1) | BIT(0));
    //! set systick prescaler
    //! every 1 msecond
    STK_RVR = (clock_freq / 1000);
    STK_CVR = 0;

    //! high priority for systick exception
    SHPR3 |= (0x0f << 24);
    //! the lowest possible priority for PendSV exception
    SHPR3 |= (0xff << 16);
}

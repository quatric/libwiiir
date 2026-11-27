/*
 * Wii transmitter: modulates the sensor bar through its GPIO.
 *
 * Based on WiiIR by Dakota Thorpe, used with permission.
 * Copyright 2025 Dakota Thorpe
 * Copyright 2026 quatric
 * SPDX-License-Identifier: Apache-2.0
 */
#include <unistd.h>
#include <gccore.h>
#include <ogc/lwp_watchdog.h>

#include "ir_wii.h"

#define HW_GPIOB_OUT ((vu32 *)0xCD0000C0)
#define GPIO_SENSOR_BAR 0x100

/* The carrier is bit-banged against the timebase (not usleep, whose
 * scheduling jitter is longer than a 38 kHz half period) with interrupts off.
 * Every edge has an absolute deadline, so errors do not add up. */
static inline void wait_until(u64 t)
{
    while (gettime() < t)
        ;
}

int IR_SendTimings(uint32_t frequency, float duty_cycle,
                   const uint32_t *timings, size_t count)
{
    if (!timings || !count || frequency < 10000 || frequency > 500000 ||
        duty_cycle <= 0.0f || duty_cycle >= 1.0f)
        return -1;

    /* The trailing gap is waited out with interrupts back on. */
    uint32_t tail = count % 2 == 0 ? timings[--count] : 0;

    const u64 clock = TB_TIMER_CLOCK * 1000ULL; /* timebase ticks per second */
    const u64 on = (u64)(clock * duty_cycle) / frequency;

    u32 level = IRQ_Disable();
    u32 others = *HW_GPIOB_OUT & ~GPIO_SENSOR_BAR;
    u32 bar = *HW_GPIOB_OUT & GPIO_SENSOR_BAR; /* restored afterwards for pointing */
    *HW_GPIOB_OUT = others;

    u64 now = gettime();
    for (size_t i = 0; i < count; i++) {
        u64 end = now + (u64)timings[i] * clock / 1000000;
        if (i % 2 == 0) {
            for (u64 k = 0;; k++) {
                u64 start = now + k * clock / frequency;
                if (start >= end)
                    break;
                *HW_GPIOB_OUT = others | GPIO_SENSOR_BAR;
                wait_until(start + on < end ? start + on : end);
                *HW_GPIOB_OUT = others;
                u64 next = now + (k + 1) * clock / frequency;
                wait_until(next < end ? next : end);
            }
        }
        wait_until(end);
        now = end;
    }

    *HW_GPIOB_OUT = others | bar;
    IRQ_Restore(level);
    if (tail)
        usleep(tail);
    return 0;
}

/*
 * Wii transmitter: modulates the sensor bar through its GPIO.
 *
 * Based on WiiIR by Dakota Thorpe, used with permission; the transmitter follows OptimizeIR's IR blaster
 * (Dakota Thorpe, after SingIR).
 * Copyright 2025-2026 Dakota Thorpe
 * Copyright 2026 quatric
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdlib.h>
#include <unistd.h>
#include <gccore.h>
#include <ogc/lwp_watchdog.h>

#include "ir_wii.h"

#define HW_GPIOB_OUT ((vu32 *)0xCD0000C0)
#define GPIO_SENSOR_BAR 0x100

/* The carrier is bit-banged against the timebase (not usleep, whose scheduling jitter is longer than a 38 kHz
 * half period) with interrupts off, the way OptimizeIR's blaster does it. The frame is first turned into segments,
 * each a mark of whole carrier cycles (as receivers count them) and the space after it, in timebase ticks, so no
 * arithmetic but a shift and an add is left between edges. Then every edge gets an absolute 32-bit timebase
 * deadline, so loop overhead and MMIO latency never add up; the carrier period is fixed point (Q24.8 ticks), so
 * there's no rounding drift; the GPIO is read once, and the first edge is scheduled a little ahead so it's never
 * late. */
typedef struct {
    u32 cycles;         /* carrier cycles in the mark */
    u32 space;          /* ticks of silence after it */
} segment;

static inline __attribute__((always_inline)) u32 tb(void)
{
    u32 t;
    __asm__ volatile("mftb %0" : "=r"(t));
    return t;
}

static inline __attribute__((always_inline)) void wait_until(u32 deadline)
{
    while ((s32)(tb() - deadline) < 0)
        __asm__ volatile("nop; nop; nop; nop");
}

#define START_LEAD_US 20

int IR_SendTimings(uint32_t frequency, float duty_cycle,
                   const uint32_t *timings, size_t count)
{
    if (!timings || !count || frequency < 10000 || frequency > 500000 ||
        duty_cycle <= 0.0f || duty_cycle >= 1.0f)
        return -1;

    /* The trailing gap is waited out with interrupts back on. */
    uint32_t tail = count % 2 == 0 ? timings[--count] : 0;

    const u64 clock = TB_TIMER_CLOCK * 1000ULL;                 /* timebase ticks per second */
    const u32 period_q8 = (u32)((clock * 256 + frequency / 2) / frequency);
    const u32 on = (u32)((period_q8 * (double)duty_cycle) / 256.0 + 0.5);

    size_t nseg = (count + 1) / 2;
    segment *seg = malloc(nseg * sizeof(*seg));
    if (!seg)
        return -1;
    for (size_t i = 0; i < nseg; i++) {
        seg[i].cycles = (u32)(((u64)timings[2 * i] * frequency + 500000) / 1000000);
        seg[i].space = 2 * i + 1 < count ? (u32)((u64)timings[2 * i + 1] * clock / 1000000) : 0;
    }

    u32 level = IRQ_Disable();
    const u32 gpio = *HW_GPIOB_OUT;
    const u32 led_off = gpio & ~GPIO_SENSOR_BAR, led_on = led_off | GPIO_SENSOR_BAR;
    *HW_GPIOB_OUT = led_off;

    u32 t = tb() + (u32)(clock * START_LEAD_US / 1000000);
    for (size_t i = 0; i < nseg; i++) {
        for (u32 k = 0; k < seg[i].cycles; k++) {
            u32 t_on = t + (u32)(((u64)k * period_q8) >> 8);
            wait_until(t_on);
            *HW_GPIOB_OUT = led_on;
            wait_until(t_on + on);
            *HW_GPIOB_OUT = led_off;
        }
        t += (u32)(((u64)seg[i].cycles * period_q8) >> 8) + seg[i].space;
        if (seg[i].space)
            wait_until(t);
    }

    *HW_GPIOB_OUT = gpio;                                       /* the bar as it was, for pointing */
    IRQ_Restore(level);
    free(seg);
    if (tail)
        usleep(tail);
    return 0;
}

#include <stdint.h>

#include "board.h"
#include "device/start_record.h"
#include "hal/system.h"
#include "registers.h"

#define SCB_CFSR 0xE000ED28u
#define SCB_HFSR 0xE000ED2Cu
#define SCB_SCR 0xE000ED10u
#define SCB_SCR_SEVONPEND (1u << 4)

enum {
    STACKED_LR_WORD = 5,
    STACKED_PC_WORD = 6,
    FAULT_POWER_HOLD_MS = 2000,
    FAULT_LIT_MS = 60000,
    FAULT_OFF_MS = 600000
};

__attribute__((section(".noinit"))) static StartRecord record;
static StartInfo info;

void board_start_record_boot(void)
{
    info = start_record_boot(&record);
}

void board_start_record_tick(uint32_t uptime_ms)
{
    start_record_tick(&record, uptime_ms);
}

void board_start_record_power_off(void)
{
    start_record_power_off(&record);
}

void board_start_record_step(HalStartStep step)
{
    start_record_step_begin(&record, step);
}

void board_start_record_step_done(void)
{
    start_record_step_end(&record);
}

void board_start_record_battery(uint32_t millivolts)
{
    start_record_battery(&record, millivolts);
}

BoardRunSnapshot board_start_record_snapshot(void)
{
    return (BoardRunSnapshot){.uptime_ms = record.uptime_ms,
                              .step = record.step,
                              .step_finished = record.step_finished != 0,
                              .millivolts = record.millivolts};
}

void device_fault_handler(const uint32_t *frame)
{
    start_record_fault(&record, register_read(SCB_CFSR), register_read(SCB_HFSR),
                       frame[STACKED_PC_WORD]);
    board_panic_fault(frame, register_read(SCB_CFSR));
    board_bluetooth_off();
    register_write(SCB_SCR, register_read(SCB_SCR) | SCB_SCR_SEVONPEND);
    uint32_t held_ms = 0;
    uint32_t lit_ms = 0;
    for (;;) {
        board_watchdog_kick();
        if ((register_read(SCB_ICSR) & SCB_ICSR_PENDSTSET) == 0) {
            __asm__ volatile("wfe");
            continue;
        }
        register_write(SCB_ICSR, SCB_ICSR_PENDSTCLR);
        held_ms = board_power_key_down() ? held_ms + 1 : 0;
        if (held_ms >= FAULT_POWER_HOLD_MS) {
            board_power_cut();
        }
        if (++lit_ms == FAULT_LIT_MS) {
            board_backlight_off();
        }
        if (lit_ms >= FAULT_OFF_MS) {
            board_power_cut();
        }
    }
}

__attribute__((naked)) void device_fault_entry(void)
{
    __asm__ volatile("mrs r0, msp\n\tb device_fault_handler");
}

HalStartInfo hal_system_start_info(void)
{
    return (HalStartInfo){.warm = info.warm,
                          .starts = info.starts,
                          .previous_uptime_ms = info.previous_uptime_ms,
                          .previous_power_off = info.previous_power_off,
                          .fault_status = info.fault_status,
                          .hard_fault_status = info.hard_fault_status,
                          .fault_pc = info.fault_address,
                          .last_step = info.last_step,
                          .last_step_finished = info.last_step_finished,
                          .last_step_ms = info.last_step_ms,
                          .last_millivolts = info.last_millivolts};
}

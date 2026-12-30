#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "device/battery_gauge.h"
#include "hal/system.h"

void board_clock_start(void);
void board_clock_record_boot(void);
uint32_t board_boot_ticks_per_microsecond(void);
void board_clock_set_rate(uint32_t ticks_per_microsecond);
uint32_t board_pclk_hz(void);
void board_delay_ms(uint32_t milliseconds);
bool board_jack_poll(void);
void board_delay_us(uint32_t microseconds);
void board_display_start(void);
void board_display_after_clock_change(void);
void board_display_service(void);
void board_backlight_off(void);
void board_backlight_full(void);
bool board_display_lit(void);
void board_display_clear(void);
void board_input_start(void);
void board_input_sample(uint32_t now_ms);
void board_wheel_sample(void);
uint32_t board_wheel_count(void);
uint8_t board_keys_sampled(void);
typedef void (*BoardScratchMix)(uint32_t *ring, uint32_t ring_frames, uint32_t consumed,
                                uint32_t buffered, uint32_t rate);
typedef struct BoardScratchHost {
    uint32_t (*wheel_count)(void);
    uint8_t (*keys_sampled)(void);
    bool (*flac_room)(uint32_t offset);
    uint32_t (*placements)(void);
    void (*set_mixer)(BoardScratchMix mix);
} BoardScratchHost;
void board_scratch_mix(uint32_t *ring, uint32_t ring_frames, uint32_t consumed, uint32_t buffered,
                       uint32_t rate);
void board_scratch_set_mixer(BoardScratchMix mix);
void board_scratch_forget(void);
uint32_t board_firmware_fingerprint(void);
void board_audio_scratch_tick(void);
bool board_core1_flac_room(uint32_t offset);
uint32_t board_core1_placements(void);
BatteryGauge board_battery_gauge(void);
void board_systick_handler(const uint32_t *frame);
void device_systick_entry(void);
void board_stall_beat(void);
void board_stall_pause(bool paused);
void board_panic_stall(uint32_t pc, uint32_t lr);
void board_panic_fault(const uint32_t *frame, uint32_t status);
void board_watchdog_start(void);
void board_watchdog_kick(void);
void board_watchdog_after_clock_change(void);
uint16_t board_battery_boot_reading(void);
const char *board_audio_current_path(void);
const char *board_audio_last_path(void);
typedef enum Core1Program {
    CORE1_PROGRAM_FLAC,
    CORE1_PROGRAM_MP3,
    CORE1_PROGRAM_AAC,
    CORE1_PROGRAM_OPUS
} Core1Program;

bool board_core1_start_stream(Core1Program program);
void board_core1_stop(void);
bool board_core1_streaming(void);
void board_audio_before_clock_change(void);
void board_audio_after_clock_change(void);
void board_audio_shut_down(void);
uint8_t board_audio_volume_level(void);
void board_audio_set_attenuation(uint8_t steps);
bool board_audio_stream_open(uint32_t rate, void (*service)(void));
uint32_t *board_audio_stream_ring(uint32_t *frames);
bool board_audio_stream_play(void);
void board_audio_stream_pause(void);
uint32_t board_audio_stream_consumed(void);
void board_audio_stream_close(void);
void board_wait_for_key(uint32_t limit_ms);
void board_main(void);
bool board_usb_listening(void);
void board_power_hold(void);
void board_power_cut(void);
bool board_power_key_down(void);
void board_panic_poll_power(uint32_t now_ms);
void board_bluetooth_off(void);
void board_bluetooth_flush_log(void);
void board_bluetooth_drop_input(void);
bool board_file_exists(const char *path);
bool board_bluetooth_routed(void);
bool board_bluetooth_powered(void);
void board_bluetooth_audio_mute(bool mute);
void board_audio_prepare_bluetooth_start(void);
void board_start_record_boot(void);
void board_start_record_tick(uint32_t uptime_ms);
void board_start_record_power_off(void);
void board_start_record_step(HalStartStep step);
void board_start_record_step_done(void);
void board_start_record_battery(uint32_t millivolts);

typedef struct BoardRunSnapshot {
    uint32_t uptime_ms;
    uint32_t step;
    bool step_finished;
    uint32_t millivolts;
} BoardRunSnapshot;

BoardRunSnapshot board_start_record_snapshot(void);
void device_fault_handler(const uint32_t *frame);
void device_fault_entry(void);

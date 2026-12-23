#include "battery_log.h"

#include "core/deadline.h"
#include "core/string_builder.h"
#include "hal/power.h"
#include "hal/storage.h"
#include "hal/system.h"

const char BATTERY_LOG_SWITCH_PATH[] = "/.echo/battery-log.on";
const char BATTERY_LOG_PATH[] = "/.echo/battery-log.txt";
static const char HEADER[] = "next ";

static bool active;
static uint32_t next_line;
static uint32_t next_ms;

static void write_line(uint32_t index, StringBuilder *line)
{
    while (line->length + 1 < BATTERY_LOG_LINE_BYTES) {
        string_builder_append_char(line, ' ');
    }
    string_builder_append_char(line, '\n');
    (void)hal_file_write_at(BATTERY_LOG_PATH, index * BATTERY_LOG_LINE_BYTES, line->buffer,
                            BATTERY_LOG_LINE_BYTES);
}

static uint32_t saved_next_line(void)
{
    HalFile file;
    char header[BATTERY_LOG_LINE_BYTES];
    if (!hal_file_open(&file, BATTERY_LOG_PATH)) {
        return 1;
    }
    bool read = file.size >= sizeof header && hal_file_read(file, 0, header, sizeof header);
    hal_file_close(&file);
    uint32_t value = 0;
    for (uint32_t index = 0; read && index < sizeof HEADER - 1; index++) {
        read = header[index] == HEADER[index];
    }
    for (uint32_t index = sizeof HEADER - 1; read && index < sizeof header; index++) {
        if (header[index] < '0' || header[index] > '9') {
            break;
        }
        value = value * 10u + (uint32_t)(header[index] - '0');
    }
    return read && value > 0 && value <= BATTERY_LOG_LINES ? value : 1;
}

void battery_log_start(uint32_t now_ms)
{
    HalFile file;
    if (active || !hal_file_open(&file, BATTERY_LOG_SWITCH_PATH)) {
        return;
    }
    hal_file_close(&file);
    HalReserveResult reserved =
        hal_file_reserve(BATTERY_LOG_PATH, BATTERY_LOG_LINE_BYTES * BATTERY_LOG_LINES);
    if (reserved != HAL_RESERVE_EXISTS && reserved != HAL_RESERVE_CREATED) {
        return;
    }
    next_line = reserved == HAL_RESERVE_EXISTS ? saved_next_line() : 1;
    next_ms = now_ms;
    active = true;
}

bool battery_log_active(void)
{
    return active;
}

void battery_log_update(uint32_t now_ms, BatteryLogState state)
{
    if (!active || !deadline_reached(now_ms, next_ms)) {
        return;
    }
    next_ms = now_ms + BATTERY_LOG_PERIOD_MS;
    if (next_line >= BATTERY_LOG_LINES) {
        active = false;
        return;
    }
    HalBattery battery = hal_power_battery();
    char text[BATTERY_LOG_LINE_BYTES + 1];
    StringBuilder line = string_builder_make(text, sizeof text);
    string_builder_append_unsigned(&line, now_ms / BATTERY_LOG_PERIOD_MS);
    string_builder_append(&line, " ");
    string_builder_append_unsigned(&line, battery.known ? battery.millivolts : 0u);
    string_builder_append(&line, "mV s");
    string_builder_append_unsigned(&line, state.screen_on ? 1u : 0u);
    string_builder_append(&line, " p");
    string_builder_append_unsigned(&line, state.playback);
    string_builder_append(&line, " b");
    string_builder_append_unsigned(&line, state.bluetooth);
    string_builder_append(&line, " c");
    string_builder_append_unsigned(&line, hal_system_clock_mhz());
    string_builder_append(&line, " u");
    string_builder_append_unsigned(&line, battery.usb_power ? 1u : 0u);
    write_line(next_line, &line);
    next_line++;
    line = string_builder_make(text, sizeof text);
    string_builder_append(&line, HEADER);
    string_builder_append_unsigned(&line, next_line);
    write_line(0, &line);
}

#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    BT_LOG_PAGE_BYTES = 512,
    BT_LOG_PAGES = 32,
    BT_LOG_FILE_BYTES = BT_LOG_PAGE_BYTES * BT_LOG_PAGES,
    BT_LOG_QUIET_MS = 1000,
    BT_LOG_BYTE_GAP_MS = 20,
    BT_LOG_LONGEST_MS = 10000
};

typedef bool (*BtLogWriter)(uint32_t offset, const uint8_t *bytes, uint32_t length);

typedef struct BtLog {
    uint8_t page[BT_LOG_PAGE_BYTES];
    uint16_t used;
    uint16_t index;
    bool dirty;
    uint32_t added_ms;
    uint32_t dirty_ms;
} BtLog;

bool bt_log_start(BtLog *log, BtLogWriter write, uint32_t now_ms);
void bt_log_add(BtLog *log, const uint8_t *bytes, uint32_t length, uint32_t now_ms);
bool bt_log_due(const BtLog *log, uint32_t now_ms, uint32_t last_byte_ms);
bool bt_log_flush(BtLog *log, BtLogWriter write, uint32_t now_ms);
void bt_log_stop(BtLog *log);

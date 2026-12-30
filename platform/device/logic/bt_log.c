#include "device/bt_log.h"

static const uint8_t BOOT_MARK[] = "BOOT\n";

bool bt_log_start(BtLog *log, BtLogWriter write, uint32_t now_ms)
{
    *log = (BtLog){0};
    bool written = true;
    for (uint32_t page = 0; page < BT_LOG_PAGES && log->index < BT_LOG_PAGES; page++) {
        written = write(page * BT_LOG_PAGE_BYTES, log->page, BT_LOG_PAGE_BYTES) && written;
    }
    bt_log_add(log, BOOT_MARK, sizeof BOOT_MARK - 1, now_ms);
    return bt_log_flush(log, write, now_ms) && written;
}

void bt_log_add(BtLog *log, const uint8_t *bytes, uint32_t length, uint32_t now_ms)
{
    if (log->index >= BT_LOG_PAGES || length == 0) {
        return;
    }
    if (!log->dirty) {
        log->dirty_ms = now_ms;
    }
    while (length-- > 0 && log->used < BT_LOG_PAGE_BYTES) {
        log->page[log->used++] = *bytes++;
    }
    log->dirty = true;
    log->added_ms = now_ms;
}

bool bt_log_due(const BtLog *log, uint32_t now_ms, uint32_t last_byte_ms)
{
    if (!log->dirty) {
        return false;
    }
    bool settled = now_ms - last_byte_ms >= BT_LOG_BYTE_GAP_MS &&
                   (now_ms - log->added_ms >= BT_LOG_QUIET_MS || log->used == BT_LOG_PAGE_BYTES);
    return settled || now_ms - log->dirty_ms >= BT_LOG_LONGEST_MS;
}

bool bt_log_flush(BtLog *log, BtLogWriter write, uint32_t now_ms)
{
    if (!log->dirty) {
        return true;
    }
    if (!write((uint32_t)log->index * BT_LOG_PAGE_BYTES, log->page, BT_LOG_PAGE_BYTES)) {
        log->added_ms = now_ms;
        log->dirty_ms = now_ms;
        return false;
    }
    log->dirty = false;
    if (log->used == BT_LOG_PAGE_BYTES) {
        log->used = 0;
        log->index++;
        for (uint32_t index = 0; index < BT_LOG_PAGE_BYTES; index++) {
            log->page[index] = 0;
        }
    }
    return true;
}

void bt_log_stop(BtLog *log)
{
    log->index = BT_LOG_PAGES;
    log->dirty = false;
}

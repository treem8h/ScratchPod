#include <string.h>

#include "bluetooth_manager.h"
#include "check.h"
#include "core/hash.h"
#include "device/bt_module.h"
#include "hal/storage.h"

enum { REPLY_CAPACITY = 4096, FILE_BYTES = 8 + 38 * BLUETOOTH_SAVED_CAPACITY + 4 };

typedef struct Reply {
    uint32_t at;
    char text[16];
    size_t length;
} Reply;

static BtModule module;
static bool powered;
static uint32_t now;
static int disconnects_sent;
static int power_ons;
static Reply replies[REPLY_CAPACITY];
static int reply_count;
static uint8_t linked_to;
static uint8_t store_bytes[FILE_BYTES];
static uint32_t disconnect_delay = 0;
static uint32_t unlink_at;

static void reply(uint32_t delay, const char *text, size_t length)
{
    if (reply_count == REPLY_CAPACITY) return;
    Reply *entry = &replies[reply_count++];
    entry->at = now + delay;
    memcpy(entry->text, text, length);
    entry->length = length;
}

static void send(const BtModuleFrame *frame)
{
    char letter = (char)frame->bytes[1];
    if (letter == 'T') {
        disconnects_sent++;
        if (disconnect_delay == 0) linked_to = 0;
        unlink_at = now + disconnect_delay;
        reply(20 + disconnect_delay, "CTOK", 4);
    } else if (letter == 'H' || letter == 'L') {
        reply(20, "CHOK", 4);
        linked_to = frame->bytes[4];
    } else if (letter == 'Q') {
        if (linked_to) {
            char text[11] = {'C', 'Q', 'O', '0', '6'};
            memset(text + 5, linked_to, 6);
            reply(10, text, sizeof text);
        } else {
            reply(10, "CQS", 3);
        }
    }
}

void hal_bluetooth_set_power(bool on)
{
    if (on) {
        if (!powered) {
            bt_module_power_on(&module, now);
            powered = true;
            power_ons++;
            reply(200, "CV15", 4);
        }
        return;
    }
    powered = false;
    bt_module_power_off(&module);
    reply_count = 0;
}

void hal_bluetooth_scan(void) {}
void hal_bluetooth_stop_scan(void) {}
void hal_bluetooth_connect(uint8_t index) { (void)index; }

void hal_bluetooth_connect_device(const HalBluetoothDevice *device, bool reconnect)
{
    BtModuleFrame frame;
    if (powered && bt_module_connect_device(&module, device, reconnect, now, &frame)) send(&frame);
}

void hal_bluetooth_disconnect(void)
{
    BtModuleFrame frame;
    if (powered && bt_module_disconnect(&module, now, &frame)) send(&frame);
}

void hal_bluetooth_set_stream(bool on)
{
    BtModuleFrame frame;
    if (powered && module.status.streaming != on && bt_module_set_stream(&module, on, now, &frame))
        send(&frame);
}

void hal_bluetooth_save_trace(void) {}
const HalBluetoothStatus *hal_bluetooth_status(void) { return &module.status; }

bool hal_file_open(HalFile *file, const char *path)
{
    (void)path;
    file->size = sizeof store_bytes;
    return true;
}

bool hal_file_read(HalFile file, uint32_t offset, void *buffer, uint32_t length)
{
    (void)file;
    memcpy(buffer, store_bytes + offset, length);
    return true;
}

void hal_file_close(HalFile *file) { (void)file; }

bool hal_file_write(const char *path, const void *bytes, uint32_t length)
{
    (void)path;
    memcpy(store_bytes, bytes, length);
    return true;
}

static void step(uint32_t milliseconds)
{
    for (uint32_t end = now + milliseconds; now < end; now++) {
        if (powered) {
            if (disconnect_delay && now == unlink_at) linked_to = 0;
            for (int index = 0; index < reply_count; index++) {
                Reply *entry = &replies[index];
                if (entry->length && entry->at <= now) {
                    for (size_t byte = 0; byte < entry->length; byte++)
                        bt_module_receive(&module, (uint8_t)entry->text[byte], now);
                    entry->length = 0;
                }
            }
            BtModuleFrame frame;
            if (bt_module_poll(&module, now, &frame)) send(&frame);
        }
        bluetooth_manager_update(now);
    }
}

static void start_linked_to_a(void)
{
    memset(store_bytes, 0, sizeof store_bytes);
    memcpy(store_bytes, "NBT1", 4);
    store_bytes[4] = 1;
    store_bytes[5] = 2;
    memset(store_bytes + 8, 0xA, 6);
    memcpy(store_bytes + 14, "A", 2);
    memset(store_bytes + 8 + 38, 0xB, 6);
    memcpy(store_bytes + 14 + 38, "B", 2);
    uint32_t checksum = hash_update(HASH_START, store_bytes, FILE_BYTES - 4);
    for (int i = 0; i < 4; i++) store_bytes[FILE_BYTES - 4 + i] = (uint8_t)(checksum >> (8 * i));
    powered = false;
    reply_count = 0;
    linked_to = 0;
    disconnect_delay = 0;
    now = 1000;
    bluetooth_manager_init(now);
    step(20000);
    CHECK(bluetooth_manager_linked());
    CHECK(bluetooth_manager_is_connected(bluetooth_manager_device(0)));
}

static void switching_headphones_sends_one_disconnect_and_needs_no_restart(void)
{
    start_linked_to_a();
    disconnects_sent = 0;
    power_ons = 0;
    bluetooth_manager_connect(1, now);
    bool restarted = false;
    for (int ms = 0; ms < 10000; ms++) {
        step(1);
        restarted |= strcmp(bluetooth_manager_status(), "Restarting Bluetooth...") == 0;
    }
    CHECK(!restarted);
    CHECK_EQUAL(0, power_ons);
    CHECK_EQUAL(1, disconnects_sent);
    CHECK(bluetooth_manager_linked());
    CHECK(bluetooth_manager_is_connected(bluetooth_manager_device(1)));
}

static void a_link_report_before_the_disconnect_reply_sends_no_second_disconnect(void)
{
    start_linked_to_a();
    disconnect_delay = 7000;
    disconnects_sent = 0;
    bluetooth_manager_connect(1, now);
    for (int ms = 0; ms < 15000; ms++) step(1);
    CHECK_EQUAL(1, disconnects_sent);
    CHECK(bluetooth_manager_linked());
    CHECK(bluetooth_manager_is_connected(bluetooth_manager_device(1)));
}

static void the_first_headphone_key_after_a_bluetooth_restart_counts(void)
{
    start_linked_to_a();
    reply(5, "CC", 2);
    step(10);
    CHECK_EQUAL(BLUETOOTH_REMOTE_TOGGLE, bluetooth_manager_take_remote());
    linked_to = 0;
    bluetooth_manager_init(now);
    step(5000);
    CHECK(bluetooth_manager_linked());
    reply(5, "CC", 2);
    step(10);
    CHECK_EQUAL(BLUETOOTH_REMOTE_TOGGLE, bluetooth_manager_take_remote());
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(switching_headphones_sends_one_disconnect_and_needs_no_restart),
        TEST_CASE(a_link_report_before_the_disconnect_reply_sends_no_second_disconnect),
        TEST_CASE(the_first_headphone_key_after_a_bluetooth_restart_counts),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}

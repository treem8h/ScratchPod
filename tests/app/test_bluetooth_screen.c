#include <string.h>
#include "check.h"
#include "bluetooth_manager.h"
#include "default_theme.h"
#include "fake_hal.h"
#include "screens/bluetooth_screen.h"

static BluetoothScreen ui;
static const HalBluetoothDevice phones = {{1,2,3,4,5,6}, "WH-1000XM5"};
static void reset(void)
{
    fake_hal_reset();
    bluetooth_manager_init(1000);
    bluetooth_screen_init(&ui, &DEFAULT_THEME);
    ui.screen.enter(&ui, 1000);
}
static void press(Key key)
{
    ui.screen.handle_key(&ui, (KeyEvent){key, KEY_GESTURE_PRESS}, 1100);
}
static void pair(void)
{
    bluetooth_manager_set_enabled(true, 1000);
    HalBluetoothStatus *s = fake_hal_bluetooth();
    s->state = HAL_BLUETOOTH_READY;
    s->devices[0] = phones;
    s->device_count = 1;
    bluetooth_manager_pairing(true);
    bluetooth_manager_pair(0, 1500);
    s->state = HAL_BLUETOOTH_CONNECTED;
    s->connected = phones;
    bluetooth_manager_update(2000);
    CHECK(!s->streaming);
    bluetooth_manager_update(3000);
    bluetooth_manager_pairing(false);
}
static void off_by_default_and_opening_does_not_enable(void)
{
    reset();
    CHECK(!bluetooth_manager_enabled());
    CHECK(!fake_hal_bluetooth_powered());
    CHECK(strcmp("Off", ui.model.detail(&ui, 0)) == 0);
    CHECK_EQUAL(BLUETOOTH_MAIN, ui.page);
}
static void pairing_menu_waits_for_ready_then_searches(void)
{
    reset(); press(KEY_WHEEL_DOWN); press(KEY_PLAY);
    CHECK_EQUAL(BLUETOOTH_PAIR, ui.page);
    ui.screen.update(&ui, 1200);
    CHECK_EQUAL(0, fake_hal_bluetooth_scan_count());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    ui.screen.update(&ui, 1500);
    ui.screen.update(&ui, 1600);
    CHECK_EQUAL(1, fake_hal_bluetooth_scan_count());
    press(KEY_BACK);
    CHECK_EQUAL(BLUETOOTH_MAIN, ui.page);
    CHECK(fake_hal_bluetooth_powered());
    CHECK_EQUAL(HAL_BLUETOOTH_READY, fake_hal_bluetooth()->state);
}
static void connection_is_saved_and_audio_starts_automatically(void)
{
    reset(); pair();
    CHECK_EQUAL(1, bluetooth_manager_count());
    CHECK(strcmp(phones.name, bluetooth_manager_device(0)->name) == 0);
    CHECK(fake_hal_bluetooth()->streaming);
    ui.screen.handle_key(&ui, (KeyEvent){KEY_BACK, KEY_GESTURE_PRESS}, 2100);
    CHECK(fake_hal_bluetooth_powered());
    CHECK_EQUAL(HAL_BLUETOOTH_CONNECTED, fake_hal_bluetooth()->state);
}
static int boot_attempts(uint32_t from, uint32_t to)
{
    int before = fake_hal_bluetooth_connect_count();
    for (uint32_t now = from; now <= to; now += 100) {
        HalBluetoothStatus *status = fake_hal_bluetooth();
        if (status->state == HAL_BLUETOOTH_STARTING || status->state == HAL_BLUETOOTH_CONNECTING)
            status->state = HAL_BLUETOOTH_READY;
        bluetooth_manager_update(now);
    }
    return fake_hal_bluetooth_connect_count() - before;
}
static void boot_tries_the_last_device_twice_then_stays_idle(void)
{
    reset(); pair();
    bluetooth_manager_init(3000);
    CHECK(bluetooth_manager_enabled());
    CHECK_EQUAL(1, bluetooth_manager_count());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    CHECK_EQUAL(2, boot_attempts(3100, 600000));
    CHECK(fake_hal_bluetooth_powered());
    CHECK_EQUAL(0, fake_hal_bluetooth_scan_count());
    CHECK_EQUAL(BLUETOOTH_EVENT_NONE, bluetooth_manager_take_event());
    CHECK_EQUAL(BLUETOOTH_QUICK_OFFER, bluetooth_manager_quick(0, 600000));
}
static void boot_connects_when_the_headphones_answer(void)
{
    reset(); pair();
    bluetooth_manager_init(3000);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(3100);
    CHECK_EQUAL(HAL_BLUETOOTH_CONNECTING, fake_hal_bluetooth()->state);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(3500);
    CHECK(bluetooth_manager_linked());
    CHECK_EQUAL(BLUETOOTH_EVENT_CONNECTED, bluetooth_manager_take_event());
}
static void bluetooth_off_boots_off(void)
{
    reset(); pair();
    bluetooth_manager_set_enabled(false, 3000);
    int attempts = fake_hal_bluetooth_connect_count();
    bluetooth_manager_init(4000);
    CHECK(!bluetooth_manager_enabled());
    CHECK(!fake_hal_bluetooth_powered());
    CHECK_EQUAL(0, boot_attempts(4100, 100000));
    CHECK_EQUAL(attempts, fake_hal_bluetooth_connect_count());
}
static void headphones_that_connect_by_themselves_are_accepted(void)
{
    reset(); pair();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    int attempts = fake_hal_bluetooth_connect_count();
    bluetooth_manager_update(3000);
    bluetooth_manager_update(60000);
    CHECK_EQUAL(attempts, fake_hal_bluetooth_connect_count());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    fake_hal_bluetooth()->connected = phones;
    bluetooth_manager_update(61000);
    bluetooth_manager_update(62100);
    CHECK(bluetooth_manager_linked());
    CHECK(fake_hal_bluetooth()->streaming);
    CHECK_EQUAL(BLUETOOTH_QUICK_CONNECTED, bluetooth_manager_quick(0, 62100));
}
static int run_failing_module(uint32_t from, uint32_t to, uint32_t *times)
{
    int restarts = 0;
    bool was_powered = fake_hal_bluetooth_powered();
    for (uint32_t now = from; now <= to; now += 100) {
        if (fake_hal_bluetooth()->state == HAL_BLUETOOTH_STARTING)
            fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
        bluetooth_manager_update(now);
        bool powered = fake_hal_bluetooth_powered();
        if (was_powered && !powered) times[restarts++] = now;
        was_powered = powered;
    }
    return restarts;
}
static void nothing_restarts_the_module_unless_the_user_connects(void)
{
    reset(); pair();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    uint32_t times[8] = {0};
    CHECK_EQUAL(0, run_failing_module(3000, 600000, times));
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_NO_REPLY;
    CHECK_EQUAL(0, run_failing_module(600100, 700000, times));
    CHECK(fake_hal_bluetooth_powered());
}
static void a_failed_user_connect_restarts_once_and_retries_the_same_headphones(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    int attempts = fake_hal_bluetooth_connect_count();
    bluetooth_manager_connect(0, 5000);
    CHECK_EQUAL(attempts + 1, fake_hal_bluetooth_connect_count());
    bluetooth_manager_update(5100);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(5200);
    CHECK(!fake_hal_bluetooth_powered());
    CHECK_EQUAL(BLUETOOTH_QUICK_RESTARTING, bluetooth_manager_quick(0, 5200));
    bluetooth_manager_update(6800);
    CHECK(fake_hal_bluetooth_powered());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(7000);
    CHECK_EQUAL(attempts + 2, fake_hal_bluetooth_connect_count());
    CHECK(memcmp(phones.address, fake_hal_bluetooth()->connected.address, 6) == 0);
    CHECK_EQUAL(BLUETOOTH_QUICK_TRYING, bluetooth_manager_quick(0, 7000));
    bluetooth_manager_update(7100);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(7200);
    CHECK(fake_hal_bluetooth_powered());
    CHECK_EQUAL(BLUETOOTH_QUICK_FAILED, bluetooth_manager_quick(0, 7200));
    uint32_t times[8] = {0};
    CHECK_EQUAL(0, run_failing_module(7300, 300000, times));
    CHECK_EQUAL(attempts + 2, fake_hal_bluetooth_connect_count());
}
static void a_silent_module_is_restarted_only_during_a_user_connect(void)
{
    reset(); pair();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_NO_REPLY;
    bluetooth_manager_update(5000);
    CHECK(fake_hal_bluetooth_powered());
    bluetooth_manager_connect(0, 5100);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_NO_REPLY;
    bluetooth_manager_update(5200);
    CHECK(!fake_hal_bluetooth_powered());
    bluetooth_manager_update(6800);
    CHECK_EQUAL(HAL_BLUETOOTH_STARTING, fake_hal_bluetooth()->state);
}
static void manual_disconnect_stays_disconnected_until_requested(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    int attempts = fake_hal_bluetooth_connect_count();
    bluetooth_manager_update(3000); bluetooth_manager_update(30000);
    CHECK_EQUAL(attempts, fake_hal_bluetooth_connect_count());
    bluetooth_manager_connect(0, 31000);
    CHECK_EQUAL(attempts + 1, fake_hal_bluetooth_connect_count());
}
static void off_is_saved_and_preserves_devices(void)
{
    reset(); pair(); bluetooth_manager_set_enabled(false, 3000);
    bluetooth_manager_init(4000);
    CHECK(!bluetooth_manager_enabled());
    CHECK(!fake_hal_bluetooth_powered());
    CHECK_EQUAL(1, bluetooth_manager_count());
    bluetooth_manager_update(30000);
    CHECK_EQUAL(HAL_BLUETOOTH_OFF, fake_hal_bluetooth()->state);
}
static void forget_requires_confirmation_and_prevents_reconnection(void)
{
    reset(); pair();
    list_view_select(&ui.list, 2, 2000); press(KEY_PLAY); press(KEY_PLAY);
    CHECK_EQUAL(BLUETOOTH_DEVICE, ui.page);
    press(KEY_WHEEL_DOWN); press(KEY_PLAY);
    CHECK_EQUAL(BLUETOOTH_FORGET, ui.page);
    CHECK_EQUAL(1, bluetooth_manager_count());
    press(KEY_PLAY); /* Cancel is initially selected. */
    CHECK_EQUAL(1, bluetooth_manager_count());
    press(KEY_WHEEL_DOWN); press(KEY_PLAY); press(KEY_WHEEL_DOWN); press(KEY_PLAY);
    CHECK_EQUAL(0, bluetooth_manager_count());
    CHECK_EQUAL(BLUETOOTH_SAVED, ui.page);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    fake_hal_bluetooth()->connected = phones;
    bluetooth_manager_update(4000);
    CHECK_EQUAL(HAL_BLUETOOTH_READY, fake_hal_bluetooth()->state);
    bluetooth_manager_init(5000);
    CHECK_EQUAL(0, bluetooth_manager_count());
}
static void corrupted_storage_defaults_to_off(void)
{
    reset();
    uint8_t corrupt[240] = {'N','B','T','1',1,255};
    fake_hal_add_file(BLUETOOTH_STORE_PATH, corrupt, sizeof corrupt);
    bluetooth_manager_init(1000);
    CHECK(!bluetooth_manager_enabled());
    CHECK_EQUAL(0, bluetooth_manager_count());
}
static void selecting_saved_device_can_turn_bluetooth_on(void)
{
    reset(); pair(); bluetooth_manager_set_enabled(false, 3000);
    bluetooth_manager_connect(0, 4000);
    CHECK(bluetooth_manager_enabled());
    CHECK_EQUAL(HAL_BLUETOOTH_STARTING, fake_hal_bluetooth()->state);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(4300);
    CHECK_EQUAL(HAL_BLUETOOTH_CONNECTING, fake_hal_bluetooth()->state);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(5000);
    bluetooth_manager_update(6000);
    CHECK(fake_hal_bluetooth()->streaming);
}

static void a_second_saved_device_is_only_tried_when_chosen(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    HalBluetoothDevice speaker = {{7,8,9,10,11,12}, "Speaker"};
    fake_hal_bluetooth()->devices[1] = speaker;
    fake_hal_bluetooth()->device_count = 2;
    bluetooth_manager_pairing(true);
    bluetooth_manager_pair(1, 3000);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(4000);
    bluetooth_manager_pairing(false);
    CHECK_EQUAL(2, bluetooth_manager_count());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    int attempts = fake_hal_bluetooth_connect_count();
    bluetooth_manager_update(5000); bluetooth_manager_update(60000);
    CHECK_EQUAL(attempts, fake_hal_bluetooth_connect_count());
    bluetooth_manager_connect(0, 61000);
    CHECK(strcmp(phones.name, fake_hal_bluetooth()->connected.name) == 0);
}
static void later_status_reports_do_not_reject_an_approved_session(void)
{
    reset(); pair();
    int disconnects = fake_hal_bluetooth_disconnect_count();
    fake_hal_bluetooth()->connected.address[0] ^= 0x80;
    bluetooth_manager_update(3000);
    bluetooth_manager_update(4000);
    CHECK_EQUAL(disconnects, fake_hal_bluetooth_disconnect_count());
    CHECK(fake_hal_bluetooth()->streaming);
    CHECK(bluetooth_manager_is_connected(bluetooth_manager_device(0)));
    CHECK(bluetooth_manager_forget(0));
    CHECK_EQUAL(disconnects + 1, fake_hal_bluetooth_disconnect_count());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(5000);
    CHECK_EQUAL(disconnects + 2, fake_hal_bluetooth_disconnect_count());
}

static void initial_status_address_does_not_cancel_the_requested_headphones(void)
{
    reset();
    bluetooth_manager_set_enabled(true, 1000);
    HalBluetoothStatus *status = fake_hal_bluetooth();
    status->state = HAL_BLUETOOTH_READY;
    status->devices[0] = phones;
    status->device_count = 1;
    bluetooth_manager_pairing(true);
    bluetooth_manager_pair(0, 1500);
    status->state = HAL_BLUETOOTH_CONNECTED;
    status->connected.address[0] ^= 0x80;
    status->connected.name[0] = 0;
    bluetooth_manager_update(2000);
    CHECK_EQUAL(0, fake_hal_bluetooth_disconnect_count());
    CHECK_EQUAL(1, bluetooth_manager_count());
    CHECK(memcmp(phones.address, bluetooth_manager_device(0)->address, 6) == 0);
    bluetooth_manager_update(2999);
    CHECK(!status->streaming);
    bluetooth_manager_update(3000);
    CHECK(status->streaming);
}

static void discovering_a_device_never_pairs_without_a_click(void)
{
    reset(); press(KEY_WHEEL_DOWN); press(KEY_PLAY);
    HalBluetoothStatus *status = fake_hal_bluetooth();
    status->state = HAL_BLUETOOTH_READY;
    ui.screen.update(&ui, 1500);
    status->devices[0] = phones;
    status->device_count = 1;
    for (uint32_t now = 2000; now <= 20000; now += 1000) {
        bluetooth_manager_update(now);
        ui.screen.update(&ui, now);
    }
    CHECK_EQUAL(0, fake_hal_bluetooth_connect_count());
    CHECK_EQUAL(0, bluetooth_manager_count());
    status->state = HAL_BLUETOOTH_CONNECTED;
    status->connected = phones;
    bluetooth_manager_update(21000);
    CHECK_EQUAL(0, bluetooth_manager_count());
    CHECK_EQUAL(HAL_BLUETOOTH_READY, status->state);
    CHECK(!status->streaming);
    list_view_select(&ui.list, 2, 22000);
    ui.screen.handle_key(&ui, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 22000);
    CHECK_EQUAL(1, fake_hal_bluetooth_connect_count());
    CHECK(!fake_hal_bluetooth_last_reconnect());
    status->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(23000);
    CHECK_EQUAL(1, bluetooth_manager_count());
}

static void pairing_menu_cancels_and_pauses_saved_device_reconnects(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_connect(0, 6000);
    bluetooth_manager_update(6100);
    CHECK(fake_hal_bluetooth_last_reconnect());
    CHECK_EQUAL(HAL_BLUETOOTH_CONNECTING, fake_hal_bluetooth()->state);
    int attempts = fake_hal_bluetooth_connect_count();
    bluetooth_manager_pairing(true);
    CHECK_EQUAL(HAL_BLUETOOTH_READY, fake_hal_bluetooth()->state);
    bluetooth_manager_update(20000);
    CHECK_EQUAL(attempts, fake_hal_bluetooth_connect_count());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    fake_hal_bluetooth()->connected = phones;
    bluetooth_manager_update(21000);
    CHECK_EQUAL(HAL_BLUETOOTH_READY, fake_hal_bluetooth()->state);
    CHECK_EQUAL(1, bluetooth_manager_count());
}

static void a_matching_name_does_not_authorize_an_unknown_address(void)
{
    reset(); pair(); bluetooth_manager_init(4000); bluetooth_manager_disconnect();
    HalBluetoothStatus *status = fake_hal_bluetooth();
    status->state = HAL_BLUETOOTH_CONNECTED;
    status->connected = phones;
    status->connected.address[0] ^= 0x80;
    bluetooth_manager_update(5000);
    CHECK_EQUAL(HAL_BLUETOOTH_READY, status->state);
    CHECK_EQUAL(1, bluetooth_manager_count());
    CHECK(memcmp(phones.address, bluetooth_manager_device(0)->address, 6) == 0);
}

static void add_speaker(void)
{
    bluetooth_manager_disconnect();
    HalBluetoothDevice speaker = {{7,8,9,10,11,12}, "AirPods Pro"};
    fake_hal_bluetooth()->devices[1] = speaker;
    fake_hal_bluetooth()->device_count = 2;
    bluetooth_manager_pairing(true);
    bluetooth_manager_pair(1, 3000);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(4000);
    bluetooth_manager_pairing(false);
    bluetooth_manager_disconnect();
}
static void saved_devices_are_listed_most_recent_first(void)
{
    reset(); pair(); add_speaker();
    CHECK_EQUAL(1, bluetooth_manager_recent(0));
    CHECK_EQUAL(0, bluetooth_manager_recent(1));
    CHECK_EQUAL(-1, bluetooth_manager_recent(2));
    CHECK_EQUAL(BLUETOOTH_QUICK_OFFER, bluetooth_manager_quick(0, 5000));
    bluetooth_manager_set_enabled(false, 5000);
    CHECK_EQUAL(-1, bluetooth_manager_recent(0));
}
static void a_linked_device_is_reported_as_connected(void)
{
    reset(); pair();
    CHECK(bluetooth_manager_linked());
    CHECK_EQUAL(0, bluetooth_manager_recent(0));
    CHECK_EQUAL(BLUETOOTH_QUICK_CONNECTED, bluetooth_manager_quick(0, 3000));
}
static void the_headphones_list_ticks_the_link_and_connects_another(void)
{
    reset(); pair(); add_speaker();
    bluetooth_manager_connect(0, 5000);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    fake_hal_bluetooth()->connected = phones;
    bluetooth_manager_update(5500);
    ScreenAction open = bluetooth_screen_open_headphones(&ui);
    CHECK(open.target == &ui.screen);
    ui.screen.enter(&ui, 6000);
    CHECK_EQUAL(BLUETOOTH_HEADPHONES, ui.page);
    CHECK(strcmp("Headphones", ui.screen.title) == 0);
    CHECK_EQUAL(2, ui.model.count(&ui));
    CHECK(strcmp(phones.name, ui.model.label(&ui, 0)) == 0);
    CHECK(strcmp("\xE2\x9C\x93", ui.model.detail(&ui, 0)) == 0);
    CHECK(ui.model.detail(&ui, 1) == NULL);
    ui.screen.handle_key(&ui, (KeyEvent){KEY_WHEEL_DOWN, KEY_GESTURE_PRESS}, 6100);
    ScreenAction chosen = ui.screen.handle_key(&ui, (KeyEvent){KEY_PLAY, KEY_GESTURE_PRESS}, 6200);
    CHECK_EQUAL(SCREEN_ACTION_POP, chosen.type);
    CHECK(bluetooth_manager_trying(bluetooth_manager_device(1)));
    CHECK(bluetooth_screen_open(&ui).target == &ui.screen);
    ui.screen.enter(&ui, 6300);
    CHECK_EQUAL(BLUETOOTH_MAIN, ui.page);
}
static void a_quick_connect_shows_trying_then_disappears(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    bluetooth_manager_connect(0, 5000);
    CHECK_EQUAL(BLUETOOTH_QUICK_TRYING, bluetooth_manager_quick(0, 5000));
    CHECK(strcmp("Connecting...", bluetooth_manager_status()) == 0);
    CHECK(bluetooth_manager_trying(bluetooth_manager_device(0)));
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(5500);
    CHECK_EQUAL(BLUETOOTH_QUICK_CONNECTED, bluetooth_manager_quick(0, 5500));
    CHECK(!bluetooth_manager_trying(bluetooth_manager_device(0)));
}
static void a_failed_quick_connect_restarts_then_says_not_connected(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    bluetooth_manager_connect(0, 5000);
    bluetooth_manager_update(5100);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(5200);
    CHECK_EQUAL(BLUETOOTH_QUICK_RESTARTING, bluetooth_manager_quick(0, 5200));
    CHECK(strcmp("Restarting Bluetooth...", bluetooth_manager_status()) == 0);
    uint32_t now = 5300;
    while (now < 60000 && bluetooth_manager_quick(0, now) != BLUETOOTH_QUICK_FAILED) {
        if (fake_hal_bluetooth()->state == HAL_BLUETOOTH_STARTING)
            fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
        bluetooth_manager_update(now);
        now += 100;
    }
    CHECK(now < 40000);
    CHECK(strcmp("Not connected", bluetooth_manager_status()) == 0);
    bluetooth_manager_update(now + 3500);
    CHECK_EQUAL(BLUETOOTH_QUICK_OFFER, bluetooth_manager_quick(0, now + 3500));
}
static void a_silent_user_connect_restarts_after_thirty_seconds(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    bluetooth_manager_connect(0, 5000);
    bluetooth_manager_update(20000);
    CHECK(fake_hal_bluetooth_powered());
    bluetooth_manager_update(35000);
    CHECK(!fake_hal_bluetooth_powered());
    CHECK_EQUAL(BLUETOOTH_QUICK_RESTARTING, bluetooth_manager_quick(0, 35000));
}
static void a_user_connect_reads_connecting_and_nothing_else_does(void)
{
    reset(); pair();
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    for (uint32_t now = 3000; now < 100000; now += 100) {
        bluetooth_manager_update(now);
        CHECK_EQUAL(BLUETOOTH_QUICK_OFFER, bluetooth_manager_quick(0, now));
    }
    bluetooth_manager_connect(0, 100000);
    CHECK_EQUAL(BLUETOOTH_QUICK_TRYING, bluetooth_manager_quick(0, 100000));
}
static void the_headphones_row_turns_bluetooth_on_and_connects_the_last_device(void)
{
    reset(); pair();
    bluetooth_manager_set_enabled(false, 4000);
    CHECK_EQUAL(0, bluetooth_manager_preferred());
    int attempts = fake_hal_bluetooth_connect_count();
    ScreenAction action = bluetooth_screen_open_headphones(&ui);
    CHECK_EQUAL(SCREEN_ACTION_NONE, action.type);
    CHECK(bluetooth_manager_enabled());
    CHECK(fake_hal_bluetooth_powered());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(4100);
    CHECK_EQUAL(attempts + 1, fake_hal_bluetooth_connect_count());
    CHECK_EQUAL(BLUETOOTH_QUICK_TRYING, bluetooth_manager_quick(0, 4100));
    action = bluetooth_screen_open_headphones(&ui);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, action.type);
}
static void with_two_devices_the_row_also_opens_the_list(void)
{
    reset(); pair(); bluetooth_manager_disconnect();
    HalBluetoothDevice speaker = {{7,8,9,10,11,12}, "Speaker"};
    fake_hal_bluetooth()->devices[1] = speaker;
    fake_hal_bluetooth()->device_count = 2;
    bluetooth_manager_pairing(true);
    bluetooth_manager_pair(1, 3000);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bluetooth_manager_update(4000);
    bluetooth_manager_pairing(false);
    bluetooth_manager_set_enabled(false, 5000);
    ScreenAction action = bluetooth_screen_open_headphones(&ui);
    CHECK_EQUAL(SCREEN_ACTION_PUSH, action.type);
    CHECK(bluetooth_manager_enabled());
}
static void connections_report_one_event_each(void)
{
    reset();
    CHECK_EQUAL(BLUETOOTH_EVENT_NONE, bluetooth_manager_take_event());
    pair();
    CHECK_EQUAL(BLUETOOTH_EVENT_CONNECTED, bluetooth_manager_take_event());
    CHECK_EQUAL(BLUETOOTH_EVENT_NONE, bluetooth_manager_take_event());
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(5000);
    CHECK_EQUAL(BLUETOOTH_EVENT_DISCONNECTED, bluetooth_manager_take_event());
    bluetooth_manager_connect(0, 6000);
    bluetooth_manager_update(6100);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(6200);
    bluetooth_manager_update(7800);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(8000);
    bluetooth_manager_update(8100);
    fake_hal_bluetooth()->state = HAL_BLUETOOTH_READY;
    bluetooth_manager_update(8200);
    CHECK_EQUAL(BLUETOOTH_EVENT_FAILED, bluetooth_manager_take_event());
}
static void headphone_keys_map_like_stock(void)
{
    CHECK_EQUAL(BLUETOOTH_REMOTE_TOGGLE, bluetooth_manager_remote_command('P'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_TOGGLE, bluetooth_manager_remote_command('C'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_NEXT, bluetooth_manager_remote_command('B'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_PREVIOUS, bluetooth_manager_remote_command('A'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_VOLUME_UP, bluetooth_manager_remote_command('U'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_VOLUME_DOWN, bluetooth_manager_remote_command('D'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_NONE, bluetooth_manager_remote_command('M'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_NONE, bluetooth_manager_remote_command('H'));
    CHECK_EQUAL(BLUETOOTH_REMOTE_NONE, bluetooth_manager_remote_command(0));
}

static void headphone_keys_act_once_and_only_from_the_linked_device(void)
{
    reset();
    HalBluetoothStatus *s = fake_hal_bluetooth();
    s->remote = 'B';
    s->remote_count++;
    CHECK_EQUAL(BLUETOOTH_REMOTE_NONE, bluetooth_manager_take_remote());
    pair();
    CHECK(bluetooth_manager_linked());
    CHECK_EQUAL(BLUETOOTH_REMOTE_NONE, bluetooth_manager_take_remote());
    s->remote = 'B';
    s->remote_count++;
    CHECK_EQUAL(BLUETOOTH_REMOTE_NEXT, bluetooth_manager_take_remote());
    CHECK_EQUAL(BLUETOOTH_REMOTE_NONE, bluetooth_manager_take_remote());
    s->remote = 'P';
    s->remote_count++;
    CHECK_EQUAL(BLUETOOTH_REMOTE_TOGGLE, bluetooth_manager_take_remote());
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(headphone_keys_map_like_stock),
        TEST_CASE(headphone_keys_act_once_and_only_from_the_linked_device),
        TEST_CASE(off_by_default_and_opening_does_not_enable),
        TEST_CASE(discovering_a_device_never_pairs_without_a_click),
        TEST_CASE(pairing_menu_cancels_and_pauses_saved_device_reconnects),
        TEST_CASE(a_matching_name_does_not_authorize_an_unknown_address),
        TEST_CASE(initial_status_address_does_not_cancel_the_requested_headphones),
        TEST_CASE(later_status_reports_do_not_reject_an_approved_session),
        TEST_CASE(pairing_menu_waits_for_ready_then_searches),
        TEST_CASE(connection_is_saved_and_audio_starts_automatically),
        TEST_CASE(boot_tries_the_last_device_twice_then_stays_idle),
        TEST_CASE(boot_connects_when_the_headphones_answer),
        TEST_CASE(bluetooth_off_boots_off),
        TEST_CASE(headphones_that_connect_by_themselves_are_accepted),
        TEST_CASE(nothing_restarts_the_module_unless_the_user_connects),
        TEST_CASE(a_failed_user_connect_restarts_once_and_retries_the_same_headphones),
        TEST_CASE(a_silent_module_is_restarted_only_during_a_user_connect),
        TEST_CASE(manual_disconnect_stays_disconnected_until_requested),
        TEST_CASE(off_is_saved_and_preserves_devices),
        TEST_CASE(forget_requires_confirmation_and_prevents_reconnection),
        TEST_CASE(corrupted_storage_defaults_to_off),
        TEST_CASE(selecting_saved_device_can_turn_bluetooth_on),
        TEST_CASE(a_second_saved_device_is_only_tried_when_chosen),
        TEST_CASE(saved_devices_are_listed_most_recent_first),
        TEST_CASE(a_linked_device_is_reported_as_connected),
        TEST_CASE(the_headphones_list_ticks_the_link_and_connects_another),
        TEST_CASE(a_quick_connect_shows_trying_then_disappears),
        TEST_CASE(a_failed_quick_connect_restarts_then_says_not_connected),
        TEST_CASE(a_silent_user_connect_restarts_after_thirty_seconds),
        TEST_CASE(a_user_connect_reads_connecting_and_nothing_else_does),
        TEST_CASE(the_headphones_row_turns_bluetooth_on_and_connects_the_last_device),
        TEST_CASE(with_two_devices_the_row_also_opens_the_list),
        TEST_CASE(connections_report_one_event_each),
    };
    return test_run_all(cases, sizeof cases / sizeof cases[0]);
}

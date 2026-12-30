#include "bluetooth_manager.h"

#include <string.h>
#include "core/deadline.h"
#include "core/hash.h"
#include "hal/storage.h"

const char BLUETOOTH_STORE_PATH[] = "/.echo/bluetooth.bin";
enum { RECORD_SIZE = 38, FILE_SIZE = 8 + RECORD_SIZE * BLUETOOTH_SAVED_CAPACITY + 4,
       RETRY_MS = 2000, ATTEMPT_MS = 8000, RESTART_AFTER_FAILURES = 2, RESTART_OFF_MS = 1500,
       RESTART_GAP_MS = 60000, RESTART_LIMIT = 3, USER_TIMEOUT_MS = 30000,
       QUICK_SLACK_MS = 2000, QUICK_AFTER_RESTART_MS = 20000, QUICK_FAILED_MS = 3000 };
typedef struct Saved {
    bool enabled;
    uint8_t count;
    uint8_t preferred;
    HalBluetoothDevice devices[BLUETOOTH_SAVED_CAPACITY];
} Saved;
static Saved saved;
static bool pairing, suspended, pending, automatic, save_failed, queued;
static bool pending_pair;
static bool session_authorized;
static HalBluetoothDevice session_device;
static HalBluetoothDevice target;
static uint8_t next_device, failures, restarts;
static bool restarting, retry_target, user_restarted;
static uint32_t restart_ms;
static bool quick, quick_failed;
static uint32_t quick_until_ms, quick_failed_ms;
static uint32_t attempted_ms, idle_since_ms, connected_since_ms;
static HalBluetoothState previous;
static uint8_t remote_seen;

static void set_power(bool on)
{
    hal_bluetooth_set_power(on);
    remote_seen = hal_bluetooth_status()->remote_count;
}

static bool same(const HalBluetoothDevice *a, const HalBluetoothDevice *b)
{
    return memcmp(a->address, b->address, HAL_BLUETOOTH_ADDRESS_SIZE) == 0;
}

static int find(const HalBluetoothDevice *device)
{
    for (uint8_t i = 0; i < saved.count; ++i) {
        if (same(device, &saved.devices[i])) return i;
    }
    return -1;
}

static void quick_stop(void)
{
    quick = quick_failed = false;
}

static void quick_start(uint32_t now_ms, uint32_t span_ms)
{
    quick = true;
    quick_failed = false;
    quick_until_ms = now_ms + span_ms;
}

static BluetoothEvent event;
static bool quiet;

BluetoothEvent bluetooth_manager_take_event(void)
{
    BluetoothEvent taken = event;
    event = BLUETOOTH_EVENT_NONE;
    return taken;
}

static void quick_fail(uint32_t now_ms)
{
    if (!quick) return;
    event = quiet ? BLUETOOTH_EVENT_NONE : BLUETOOTH_EVENT_FAILED;
    quiet = false;
    quick = false;
    quick_failed = true;
    quick_failed_ms = now_ms;
}

static void forget_failures(void)
{
    failures = restarts = 0;
    restarting = retry_target = user_restarted = false;
}

static bool restart_module(uint32_t now_ms)
{
    if (pairing || user_restarted || restarts >= RESTART_LIMIT ||
        (restarts && now_ms - restart_ms < RESTART_GAP_MS)) return false;
    user_restarted = true;
    retry_target = true;
    int index = find(&target);
    if (index >= 0) next_device = (uint8_t)index;
    failures = 0;
    ++restarts;
    restarting = true;
    restart_ms = now_ms;
    if (quick) quick_until_ms = now_ms + RESTART_OFF_MS + QUICK_AFTER_RESTART_MS;
    pending = automatic = queued = pending_pair = false;
    session_authorized = false;
    set_power(false);
    return true;
}

static bool store(const Saved *value)
{
    uint8_t bytes[FILE_SIZE] = {'N', 'B', 'T', '1'};
    bytes[4] = value->enabled;
    bytes[5] = value->count;
    bytes[6] = value->preferred;
    for (uint8_t i = 0; i < value->count; ++i) {
        memcpy(bytes + 8 + RECORD_SIZE * i, value->devices[i].address, 6);
        memcpy(bytes + 14 + RECORD_SIZE * i, value->devices[i].name, 32);
    }
    uint32_t checksum = hash_update(HASH_START, bytes, FILE_SIZE - 4);
    for (int i = 0; i < 4; ++i) bytes[FILE_SIZE - 4 + i] = (uint8_t)(checksum >> (8 * i));
    save_failed = !hal_file_write(BLUETOOTH_STORE_PATH, bytes, sizeof bytes);
    return !save_failed;
}

static void load(void)
{
    uint8_t bytes[FILE_SIZE];
    HalFile file;
    if (!hal_file_open(&file, BLUETOOTH_STORE_PATH)) return;
    bool ok = file.size >= FILE_SIZE && hal_file_read(file, 0, bytes, FILE_SIZE);
    hal_file_close(&file);
    if (!ok || memcmp(bytes, "NBT1", 4) != 0 || bytes[4] > 1 ||
        bytes[5] > BLUETOOTH_SAVED_CAPACITY ||
        (bytes[5] ? bytes[6] >= bytes[5] : bytes[6] != 0)) return;
    uint32_t checksum = 0;
    for (int i = 0; i < 4; ++i) checksum |= (uint32_t)bytes[FILE_SIZE - 4 + i] << (8 * i);
    if (checksum != hash_update(HASH_START, bytes, FILE_SIZE - 4)) return;
    saved.enabled = bytes[4] != 0;
    saved.count = bytes[5];
    saved.preferred = bytes[6];
    for (uint8_t i = 0; i < saved.count; ++i) {
        memcpy(saved.devices[i].address, bytes + 8 + RECORD_SIZE * i, 6);
        memcpy(saved.devices[i].name, bytes + 14 + RECORD_SIZE * i, 32);
        saved.devices[i].name[31] = 0;
    }
}

void bluetooth_manager_init(uint32_t now_ms)
{
    saved = (Saved){0};
    event = BLUETOOTH_EVENT_NONE;
    pairing = suspended = pending = automatic = save_failed = queued = false;
    pending_pair = false;
    session_authorized = false;
    next_device = 0;
    quick_stop();
    forget_failures();
    idle_since_ms = now_ms;
    previous = HAL_BLUETOOTH_OFF;
    load();
    next_device = saved.preferred;
    set_power(false);
    if (saved.enabled) set_power(true);
    if (saved.enabled && saved.count) {
        bluetooth_manager_connect((uint8_t)bluetooth_manager_preferred(), now_ms);
        quiet = true;
    }
}

bool bluetooth_manager_enabled(void) { return saved.enabled; }
uint8_t bluetooth_manager_count(void) { return saved.count; }
const HalBluetoothDevice *bluetooth_manager_device(uint8_t i)
{
    return i < saved.count ? &saved.devices[i] : NULL;
}

bool bluetooth_manager_is_connected(const HalBluetoothDevice *device)
{
    const HalBluetoothStatus *status = hal_bluetooth_status();
    return device != NULL && status->state == HAL_BLUETOOTH_CONNECTED &&
           same(device, session_authorized ? &session_device : &status->connected);
}

void bluetooth_manager_set_enabled(bool on, uint32_t now_ms)
{
    saved.enabled = on;
    suspended = pending = automatic = pairing = queued = false;
    pending_pair = false;
    session_authorized = false;
    next_device = saved.preferred;
    quick_stop();
    forget_failures();
    idle_since_ms = now_ms;
    set_power(on);
    store(&saved);
}

void bluetooth_manager_pairing(bool on)
{
    if (on && !pairing) {
        HalBluetoothState state = hal_bluetooth_status()->state;
        if (state == HAL_BLUETOOTH_CONNECTED || state == HAL_BLUETOOTH_CONNECTING) {
            bool was_suspended = suspended;
            bluetooth_manager_disconnect();
            suspended = was_suspended;
        }
        pending = pending_pair = automatic = queued = false;
        session_authorized = false;
        quick_stop();
    }
    if (pairing && !on) hal_bluetooth_stop_scan();
    pairing = on;
}
bool bluetooth_manager_pairing_on(void)
{
    return pairing;
}

void bluetooth_manager_scan(void)
{
    if (saved.enabled) hal_bluetooth_scan();
}

static void connect_device(const HalBluetoothDevice *device, bool auto_connect,
                           bool new_pair, uint32_t now_ms)
{
    target = *device;
    session_authorized = false;
    pending = true;
    pending_pair = new_pair;
    suspended = false;
    automatic = auto_connect;
    attempted_ms = now_ms;
    HalBluetoothState state = hal_bluetooth_status()->state;
    queued = state != HAL_BLUETOOTH_READY && state != HAL_BLUETOOTH_SCANNING;
    if (state == HAL_BLUETOOTH_CONNECTED || state == HAL_BLUETOOTH_CONNECTING)
        hal_bluetooth_disconnect();
    if (!queued) hal_bluetooth_connect_device(&target, !pending_pair);
}

void bluetooth_manager_pair(uint8_t index, uint32_t now_ms)
{
    const HalBluetoothStatus *status = hal_bluetooth_status();
    if (!pairing || !saved.enabled || index >= status->device_count ||
        (find(&status->devices[index]) < 0 && saved.count == BLUETOOTH_SAVED_CAPACITY)) return;
    if (status->state == HAL_BLUETOOTH_READY || status->state == HAL_BLUETOOTH_SCANNING)
        connect_device(&status->devices[index], false, true, now_ms);
}

void bluetooth_manager_connect(uint8_t index, uint32_t now_ms)
{
    if (index >= saved.count) return;
    if (!saved.enabled) bluetooth_manager_set_enabled(true, now_ms);
    if (restarting) set_power(true);
    quiet = false;
    forget_failures();
    connect_device(&saved.devices[index], false, false, now_ms);
    quick_start(now_ms, USER_TIMEOUT_MS + QUICK_SLACK_MS);
}

bool bluetooth_manager_linked(void)
{
    return session_authorized && hal_bluetooth_status()->state == HAL_BLUETOOTH_CONNECTED;
}

const HalBluetoothDevice *bluetooth_manager_last(void)
{
    if (!saved.enabled || !saved.count || pairing || bluetooth_manager_linked()) return NULL;
    return &saved.devices[saved.preferred < saved.count ? saved.preferred : 0];
}

int bluetooth_manager_preferred(void)
{
    return saved.count == 0 ? -1 : saved.preferred < saved.count ? saved.preferred : 0;
}

int bluetooth_manager_recent(uint8_t position)
{
    if (!saved.enabled || position >= saved.count) return -1;
    int preferred = saved.preferred < saved.count ? saved.preferred : 0;
    if (position == 0) return preferred;
    int index = saved.count - position;
    return index <= preferred ? index - 1 : index;
}

BluetoothQuick bluetooth_manager_quick(uint8_t index, uint32_t now_ms)
{
    if (!saved.enabled || index >= saved.count) return BLUETOOTH_QUICK_HIDDEN;
    if (bluetooth_manager_linked() && bluetooth_manager_is_connected(&saved.devices[index]))
        return BLUETOOTH_QUICK_CONNECTED;
    if (!same(&saved.devices[index], &target)) return BLUETOOTH_QUICK_OFFER;
    if (quick) return restarting ? BLUETOOTH_QUICK_RESTARTING : BLUETOOTH_QUICK_TRYING;
    if (quick_failed && now_ms - quick_failed_ms < QUICK_FAILED_MS) return BLUETOOTH_QUICK_FAILED;
    return BLUETOOTH_QUICK_OFFER;
}

bool bluetooth_manager_trying(const HalBluetoothDevice *device)
{
    return quick && device != NULL && same(device, &target);
}

void bluetooth_manager_disconnect(void)
{
    quick_stop();
    suspended = true;
    session_authorized = false;
    pending = automatic = queued = false;
    pending_pair = false;
    hal_bluetooth_disconnect();
    hal_bluetooth_set_stream(false);
}

bool bluetooth_manager_forget(uint8_t index)
{
    if (index >= saved.count) return false;
    Saved replacement = saved;
    --replacement.count;
    if (replacement.preferred == index) replacement.preferred = 0;
    else if (replacement.preferred > index) --replacement.preferred;
    for (uint8_t i = index; i < replacement.count; ++i) replacement.devices[i] = saved.devices[i + 1];
    if (!store(&replacement)) return false;
    bool active = bluetooth_manager_is_connected(&saved.devices[index]) ||
                  (pending && same(&target, &saved.devices[index]));
    saved = replacement;
    next_device = saved.preferred;
    if (active) {
        session_authorized = false;
        pending = automatic = queued = false;
        hal_bluetooth_disconnect();
        hal_bluetooth_set_stream(false);
    }
    return true;
}

const char *bluetooth_manager_status(void)
{
    if (save_failed) return "Could not save Bluetooth settings";
    if (!saved.enabled) return "Bluetooth is off";
    if (restarting) return "Restarting Bluetooth...";
    HalBluetoothState state = hal_bluetooth_status()->state;
    if (quick && state != HAL_BLUETOOTH_CONNECTED && state != HAL_BLUETOOTH_NO_REPLY)
        return "Connecting...";
    if (quick_failed && state != HAL_BLUETOOTH_CONNECTED) return "Not connected";
    switch (state) {
    case HAL_BLUETOOTH_STARTING: return "Turning on...";
    case HAL_BLUETOOTH_NO_REPLY: return "Module not responding. Turn off/on.";
    case HAL_BLUETOOTH_SCANNING: return "Searching for devices...";
    case HAL_BLUETOOTH_CONNECTING: return automatic ? "Reconnecting..." : "Connecting...";
    case HAL_BLUETOOTH_CONNECTED: return "Connected";
    default:
        if (hal_bluetooth_status()->pairing == HAL_BLUETOOTH_PAIRING_FAILED) return "Connection failed";
        return suspended ? "Disconnected" : "Ready to connect";
    }
}

void bluetooth_manager_update(uint32_t now_ms)
{
    hal_bluetooth_save_trace();
    if (!saved.enabled) return;
    const HalBluetoothStatus *status = hal_bluetooth_status();
    if (restarting) {
        if (now_ms - restart_ms >= RESTART_OFF_MS) {
            restarting = false;
            idle_since_ms = now_ms;
            set_power(true);
        }
        previous = status->state;
        return;
    }
    bool user_connect = pending && !automatic && !pending_pair;
    if (status->state == HAL_BLUETOOTH_NO_REPLY && user_connect && restart_module(now_ms)) return;
    if (retry_target && !pending && status->state == HAL_BLUETOOTH_READY) {
        retry_target = false;
        connect_device(&target, false, false, now_ms);
        previous = status->state;
        return;
    }
    if (status->state != HAL_BLUETOOTH_CONNECTED && session_authorized) {
        session_authorized = false;
        if (!suspended) event = BLUETOOTH_EVENT_DISCONNECTED;
    }
    if (quick && deadline_reached(now_ms, quick_until_ms)) quick_fail(now_ms);
    if (quick_failed && now_ms - quick_failed_ms >= QUICK_FAILED_MS) quick_failed = false;
    if (pending && !automatic && status->state != HAL_BLUETOOTH_CONNECTED &&
        now_ms - attempted_ms >= USER_TIMEOUT_MS) {
        if (!pending_pair && restart_module(now_ms)) return;
        pending = queued = false;
        retry_target = false;
        quick_fail(now_ms);
    }
    if (queued) {
        if (status->state == HAL_BLUETOOTH_CONNECTED) hal_bluetooth_disconnect();
        if (status->state == HAL_BLUETOOTH_READY || status->state == HAL_BLUETOOTH_SCANNING) {
            queued = false;
            attempted_ms = now_ms;
            hal_bluetooth_connect_device(&target, !pending_pair);
        }
        previous = status->state;
        return;
    }
    if (status->state == HAL_BLUETOOTH_CONNECTED) {
        if (pairing && !pending && !session_authorized) {
            hal_bluetooth_set_stream(false);
            hal_bluetooth_disconnect();
            return;
        }
        bool selected = pending;
        int index = selected ? find(&target) : find(&status->connected);
        if (selected && index < 0 && !pending_pair) {
            hal_bluetooth_set_stream(false);
            hal_bluetooth_disconnect();
            pending = automatic = false;
            return;
        }
        if ((!session_authorized && index < 0 && !selected) || suspended) {
            hal_bluetooth_set_stream(false);
            hal_bluetooth_disconnect();
            return;
        }
        if (!session_authorized) {
            session_device = selected ? target : saved.devices[index];
            session_authorized = true;
            event = BLUETOOTH_EVENT_CONNECTED;
            connected_since_ms = now_ms;
        }
        if (selected) {
            if (pending_pair && index < 0 && saved.count < BLUETOOTH_SAVED_CAPACITY) index = saved.count++;
            if (index >= 0) {
                saved.devices[index] = session_device;
                saved.preferred = (uint8_t)index;
                store(&saved);
            }
        }
        pending = automatic = false;
        pending_pair = false;
        quick = false;
        next_device = saved.preferred;
        failures = restarts = 0;
        if (!status->streaming && now_ms - connected_since_ms >= 1000)
            hal_bluetooth_set_stream(true);
    } else {
        bool user_failed = pending && !automatic && !pending_pair &&
                           previous == HAL_BLUETOOTH_CONNECTING && status->state == HAL_BLUETOOTH_READY;
        if (user_failed && restart_module(now_ms)) return;
        if (previous == HAL_BLUETOOTH_CONNECTED ||
            (previous != HAL_BLUETOOTH_READY && status->state == HAL_BLUETOOTH_READY))
            idle_since_ms = now_ms;
        if (user_failed) {
            pending = queued = false;
            quick_fail(now_ms);
        }
    }
    previous = status->state;
}

BluetoothRemote bluetooth_manager_remote_command(char letter)
{
    static const char KEYS[] = "PCBAUD";
    for (int i = 0; i < 6; ++i) {
        if (KEYS[i] == letter) return i ? (BluetoothRemote)i : BLUETOOTH_REMOTE_TOGGLE;
    }
    return BLUETOOTH_REMOTE_NONE;
}

BluetoothRemote bluetooth_manager_take_remote(void)
{
    const HalBluetoothStatus *status = hal_bluetooth_status();
    if (status->remote_count == remote_seen) return BLUETOOTH_REMOTE_NONE;
    remote_seen = status->remote_count;
    return bluetooth_manager_linked() ? bluetooth_manager_remote_command(status->remote)
                                      : BLUETOOTH_REMOTE_NONE;
}

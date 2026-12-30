#pragma once

#include "hal/bluetooth.h"

enum { BLUETOOTH_SAVED_CAPACITY = 6 };
extern const char BLUETOOTH_STORE_PATH[];
typedef enum BluetoothEvent {
    BLUETOOTH_EVENT_NONE,
    BLUETOOTH_EVENT_CONNECTED,
    BLUETOOTH_EVENT_DISCONNECTED,
    BLUETOOTH_EVENT_FAILED
} BluetoothEvent;

typedef enum BluetoothQuick {
    BLUETOOTH_QUICK_HIDDEN,
    BLUETOOTH_QUICK_OFFER,
    BLUETOOTH_QUICK_TRYING,
    BLUETOOTH_QUICK_RESTARTING,
    BLUETOOTH_QUICK_FAILED,
    BLUETOOTH_QUICK_CONNECTED
} BluetoothQuick;

typedef enum BluetoothRemote {
    BLUETOOTH_REMOTE_NONE,
    BLUETOOTH_REMOTE_TOGGLE,
    BLUETOOTH_REMOTE_NEXT,
    BLUETOOTH_REMOTE_PREVIOUS,
    BLUETOOTH_REMOTE_VOLUME_UP,
    BLUETOOTH_REMOTE_VOLUME_DOWN
} BluetoothRemote;

void bluetooth_manager_init(uint32_t now_ms);
void bluetooth_manager_update(uint32_t now_ms);
bool bluetooth_manager_enabled(void);
void bluetooth_manager_set_enabled(bool on, uint32_t now_ms);
uint8_t bluetooth_manager_count(void);
const HalBluetoothDevice *bluetooth_manager_device(uint8_t index);
bool bluetooth_manager_is_connected(const HalBluetoothDevice *device);
const char *bluetooth_manager_status(void);
void bluetooth_manager_pairing(bool on);
bool bluetooth_manager_pairing_on(void);
void bluetooth_manager_scan(void);
void bluetooth_manager_pair(uint8_t index, uint32_t now_ms);
void bluetooth_manager_connect(uint8_t index, uint32_t now_ms);
void bluetooth_manager_disconnect(void);
bool bluetooth_manager_forget(uint8_t index);
bool bluetooth_manager_linked(void);
const HalBluetoothDevice *bluetooth_manager_last(void);
int bluetooth_manager_recent(uint8_t position);
BluetoothQuick bluetooth_manager_quick(uint8_t index, uint32_t now_ms);
bool bluetooth_manager_trying(const HalBluetoothDevice *device);
BluetoothEvent bluetooth_manager_take_event(void);
int bluetooth_manager_preferred(void);
BluetoothRemote bluetooth_manager_remote_command(char letter);
BluetoothRemote bluetooth_manager_take_remote(void);

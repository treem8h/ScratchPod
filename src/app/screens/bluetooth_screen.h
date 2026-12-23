#pragma once
#include "ui/list_view.h"
#include "ui/screen.h"
typedef enum BluetoothPage {
    BLUETOOTH_MAIN, BLUETOOTH_PAIR, BLUETOOTH_SAVED,
    BLUETOOTH_DEVICE, BLUETOOTH_FORGET, BLUETOOTH_HEADPHONES
} BluetoothPage;
typedef struct BluetoothScreen {
    Screen screen;
    const Theme *theme;
    ListModel model;
    ListView list;
    BluetoothPage page;
    BluetoothPage start_page;
    uint8_t device;
    bool scan_requested;
    uint32_t now_ms;
} BluetoothScreen;
Screen *bluetooth_screen_init(BluetoothScreen *bluetooth, const Theme *theme);
ScreenAction bluetooth_screen_open(void *bluetooth);
ScreenAction bluetooth_screen_open_headphones(void *bluetooth);

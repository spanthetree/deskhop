#pragma once
#include <stdbool.h>
#include <stdint.h>
/* TinyUSB's own HID definitions (report structs, usages, descriptor item tags) */
#include "class/hid/hid.h"
bool tud_suspended(void);
bool tud_remote_wakeup(void);
bool tud_hid_n_ready(uint8_t);
uint8_t tud_hid_n_get_protocol(uint8_t);
bool tud_hid_n_report(uint8_t, uint8_t, void const *, uint16_t);
bool tud_hid_keyboard_report(uint8_t, uint8_t, uint8_t[6]);

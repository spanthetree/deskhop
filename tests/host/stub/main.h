/* Host-test stand-in for src/include/main.h: the real headers that mouse.c needs, minus the
   Pico SDK and TinyUSB, which tests/host/stub replaces. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <pico/util/queue.h>
#include "tusb.h"
#include "hid_parser.h"
#include "constants.h"
#include "misc.h"
#include "structs.h"
#include "user_config.h"
#include "usb_descriptors.h"
#include "mouse.h"
#include "keyboard.h"
#include "handlers.h"
#include "pinout.h"

uint64_t time_us_64(void);
void queue_packet(const uint8_t *, enum packet_type_e, int);
void set_active_output(device_t *, uint8_t);

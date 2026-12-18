/* Host-only replacements for ESP32 SDK definitions. GPL-3.0-or-later. */
#ifndef PETDISK_HARDWARE_HOST_H
#define PETDISK_HARDWARE_HOST_H
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#define PSTR(s) s
#define PROGMEM
#define sprintf_P sprintf
#define sscanf_P sscanf
#define log_i(...) ((void)0)
#define log_d(...) ((void)0)
#define log_e(...) ((void)0)
#endif

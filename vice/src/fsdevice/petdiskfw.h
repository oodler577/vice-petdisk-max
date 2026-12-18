/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef VICE_PETDISKFW_H
#define VICE_PETDISKFW_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Original firmware CSV grammar, with bounded host buffers. */
int petdiskfw_parse_config_line(const char *line, char *key, char *value);
/* Runs one LOAD transaction through the pinned firmware's state machine. */
int petdiskfw_load(unsigned int unit, const char *endpoint, const char *name,
                   const uint8_t **data, size_t *size);
int petdiskfw_write(unsigned int unit, const char *endpoint, const char *name,
                    const uint8_t *input, size_t size, unsigned int sec);
#ifdef __cplusplus
}
#endif
#endif

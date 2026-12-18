/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef VICE_PETDISKMAX_H
#define VICE_PETDISKMAX_H
#include "types.h"
struct vdrive_s;
int petdiskmax_configure(const char *url, void *unit);
int petdiskmax_fw_configure(const char *url, void *unit);
int petdiskmax_write_enable(const char *unused, void *unit);
int petdiskmax_config_file(const char *path, void *unused);
int petdiskmax_enabled(unsigned int unit);
int petdiskmax_open(struct vdrive_s *, const uint8_t *, unsigned int, unsigned int);
int petdiskmax_read(struct vdrive_s *, uint8_t *, unsigned int);
int petdiskmax_write(struct vdrive_s *, uint8_t, unsigned int);
int petdiskmax_close(struct vdrive_s *, unsigned int);
void petdiskmax_shutdown(void);
#endif

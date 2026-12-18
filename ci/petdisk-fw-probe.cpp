/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Standalone test driver for the exact host firmware object linked by VICE. */
#include <curl/curl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include "petdiskfw.h"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
extern "C" int log_message(int, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
    return 0;
}
int main(int argc, char **argv)
{
    if ((argc != 3 && argc != 4) || curl_global_init(CURL_GLOBAL_DEFAULT)) return 2;
    #ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
    #endif
    if (argc == 4) {
        uint8_t buf[65536];
        #ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
        #endif
        size_t n = fread(buf, 1, sizeof(buf), stdin);
        int rc = petdiskfw_write(10, argv[1], argv[2], buf, n, 2);
        curl_global_cleanup();
        return rc ? 1 : 0;
    }
    const uint8_t *data;
    size_t size;
    int rc = petdiskfw_load(10, argv[1], argv[2], &data, &size);
    if (!rc && fwrite(data, 1, size, stdout) != size) rc = -1;
    curl_global_cleanup();
    return rc ? 1 : 0;
}

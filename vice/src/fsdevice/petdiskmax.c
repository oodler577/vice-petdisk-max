/*
 * Read-only PETdisk MAX HTTP network drive for VICE.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "vice.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "petdiskmax.h"
#include "petdiskfw.h"
#include "cbmdos.h"
#include "fsdevice.h"
#include "fsdevicetypes.h"
#include "lib.h"
#include "log.h"
#include "machine.h"
#include "resources.h"
#include "vdrive.h"

#ifdef HAVE_LIBCURL
#include <curl/curl.h>
#define NET_LIMIT 65536U
#define DIR_LIMIT 28672U
#define MAX_PAGES 128U
#define RANGE_SIZE 512U

typedef struct {
    uint8_t *data;
    size_t size, pos, cap;
} netbuf_t;

static char *endpoints[4];
static int firmware_mode[4];
static int write_enabled[4];
static char write_name[4][16][16];
static int write_failed[4][16];
static int curl_started;
static netbuf_t channels[4][16];

static void clear(netbuf_t *b)
{
    lib_free(b->data);
    memset(b, 0, sizeof(*b));
}

static int append(netbuf_t *b, const void *data, size_t n, size_t limit)
{
    if (n > limit - b->size) {
        return -1;
    }
    if (b->size + n + 1 > b->cap) {
        b->cap = b->size + n + 1;
        b->data = lib_realloc(b->data, b->cap);
    }
    if (n) {
        memcpy(b->data + b->size, data, n);
    }
    b->size += n;
    b->data[b->size] = 0;
    return 0;
}

static size_t receive(void *src, size_t size, size_t count, void *arg)
{
    if (size && count > NET_LIMIT / size) {
        return 0;
    }
    size *= count;
    return append(arg, src, size, NET_LIMIT) ? 0 : size;
}

/* HTTP status (200 = success), or zero for transport failure. */
static long request(unsigned int unit, const char *name, const char *query, netbuf_t *out)
{
    CURL *curl = curl_easy_init();
    CURLcode result;
    char *encoded = NULL, *url;
    const char *base = endpoints[unit - 8];
    long status = 0;
    clear(out);
    if (!curl) {
        return 0;
    }
    if (name) {
        encoded = curl_easy_escape(curl, name, 0);
        if (!encoded) {
            curl_easy_cleanup(curl);
            return 0;
        }
        url = lib_msprintf("%s%sfile=%s&%s", base, strchr(base, '?') ? "&" : "?", encoded, query);
    } else {
        url = lib_msprintf("%s%s%s", base, strchr(base, '?') ? "&" : "?", query);
    }
    curl_easy_setopt(curl, CURLOPT_URL, url);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
#endif
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 3000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 8000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, out);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "VICE-PETdisk-MAX/0.1");
    result = curl_easy_perform(curl);
    if (result == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    }
    log_message(LOG_DEFAULT, "PETdisk MAX %u: GET %s%s%s -> %ld (%u bytes)%s%s",
                unit, name ? name : "", name ? " " : "", query, status,
                (unsigned int)out->size, result == CURLE_OK ? "" : " ",
                result == CURLE_OK ? "" : curl_easy_strerror(result));
    curl_free(encoded);
    lib_free(url);
    curl_easy_cleanup(curl);
    if (status != 200) {
        clear(out);
    }
    return status;
}

static int safe_name(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    if (!*p || !strcmp(s, ".") || !strcmp(s, "..")) {
        return 0;
    }
    for (; *p; p++) {
        if (*p < 32 || *p > 126 || strchr("/\\:\"*?,", *p)) {
            return 0;
        }
    }
    return 1;
}

static int word(netbuf_t *b, unsigned int value)
{
    uint8_t bytes[] = { value & 255, (value >> 8) & 255 };
    return append(b, bytes, 2, DIR_LIMIT);
}

static int dirline(netbuf_t *b, unsigned int number, const char *line)
{
    unsigned int next = 0x401 + (unsigned int)b->size - 2 + 5 + (unsigned int)strlen(line);
    return word(b, next) || word(b, number) || append(b, line, strlen(line) + 1, DIR_LIMIT);
}

static int directory(unsigned int unit, netbuf_t *out)
{
    netbuf_t body = {0};
    unsigned int page;
    int rc = -1;
    char query[40], line[80];
    if (word(out, 0x401) || dirline(out, 0, "\x12\"PETDISK MAX\"")) {
        goto done;
    }
    for (page = 0; page < MAX_PAGES; page++) {
        char *p, *end;
        unsigned int entries = 0;
        snprintf(query, sizeof(query), "d=1&p=%u", page);
        if (request(unit, NULL, query, &body) != 200 || !body.data) {
            goto done;
        }
        p = (char *)body.data;
        while (*p) {
            end = strpbrk(p, "\r\n");
            if (end) {
                *end = 0;
            }
            if (*p) {
                const char *ext = strrchr(p, '.');
                entries++;
                if (safe_name(p) && strlen(p) <= 32) {
                    snprintf(line, sizeof(line), "\"%s\" %s", p, ext && !strcmp(ext, ".PRG") ? "PRG" :
                             ext && !strcmp(ext, ".SEQ") ? "SEQ" : "FILE");
                    if (dirline(out, 0, line)) {
                        goto done;
                    }
                }
            }
            if (!end) {
                break;
            }
            p = end + 1;
        }
        if (!entries) {
            rc = word(out, 0);
            break;
        }
    }
done:
    clear(&body);
    return rc;
}

static int file_length(unsigned int unit, const char *name, size_t *len)
{
    netbuf_t reply = {0};
    char *tail;
    unsigned long value;
    long status = request(unit, name, "l=1", &reply);
    int rc = -1;
    if (status == 200 && reply.data && isdigit(reply.data[0])) {
        value = strtoul((char *)reply.data, &tail, 10);
        while (*tail && isspace((unsigned char)*tail)) {
            tail++;
        }
        if (!*tail && value >= 2 && value <= NET_LIMIT) {
            *len = value;
            rc = 0;
        }
    }
    clear(&reply);
    return rc;
}

static int download(unsigned int unit, const char *filename, netbuf_t *out)
{
    netbuf_t chunk = {0};
    char name[260], query[64];
    size_t total, begin, end;
    int rc = -1;
    if (!safe_name(filename) || strlen(filename) > 250) {
        return -1;
    }
    snprintf(name, sizeof(name), "%s%s", filename, strchr(filename, '.') ? "" : ".PRG");
    if (file_length(unit, name, &total)) {
        if (!strcmp(name, filename) || file_length(unit, filename, &total)) {
            return -1;
        }
        snprintf(name, sizeof(name), "%s", filename);
    }
    for (begin = 0; begin < total; begin = end) {
        end = begin + RANGE_SIZE;
        if (end > total) {
            end = total;
        }
        snprintf(query, sizeof(query), "s=%u&e=%u", (unsigned int)begin, (unsigned int)end);
        if (request(unit, name, query, &chunk) != 200 || chunk.size != end - begin ||
            append(out, chunk.data, chunk.size, NET_LIMIT)) {
            goto done;
        }
    }
    rc = 0;
done:
    clear(&chunk);
    return rc;
}

int petdiskmax_configure(const char *url, void *param)
{
    unsigned int unit = vice_ptr_to_uint(param);
    CURLU *parsed;
    char *scheme = NULL, *user = NULL, *fragment = NULL;
    int ok = 0;
    if (!curl_started) {
        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
            return -1;
        }
        curl_started = 1;
    }
    parsed = curl_url();
    if (parsed && url && unit >= 8 && unit <= 11 && machine_class == VICE_MACHINE_PET &&
        curl_url_set(parsed, CURLUPART_URL, url, 0) == CURLUE_OK &&
        curl_url_get(parsed, CURLUPART_SCHEME, &scheme, 0) == CURLUE_OK &&
        (!strcmp(scheme, "http") || !strcmp(scheme, "https")) &&
        curl_url_get(parsed, CURLUPART_USER, &user, 0) == CURLUE_NO_USER &&
        curl_url_get(parsed, CURLUPART_FRAGMENT, &fragment, 0) == CURLUE_NO_FRAGMENT) {
        ok = 1;
    }
    curl_free(scheme);
    curl_free(user);
    curl_free(fragment);
    curl_url_cleanup(parsed);
    if (!ok) {
        log_error(LOG_DEFAULT, "PETdisk MAX: expected HTTP(S) URL without credentials or fragment");
        return -1;
    }
    if (resources_set_int_sprintf("Drive%uTrueEmulation", 0, unit) < 0 ||
        resources_set_int_sprintf("FileSystemDevice%u", 1, unit) < 0 ||
        resources_set_int_sprintf("BusDevice%u", 1, unit) < 0) {
        return -1;
    }
    lib_free(endpoints[unit - 8]);
    endpoints[unit - 8] = lib_strdup(url);
    firmware_mode[unit - 8] = 0;
    log_message(LOG_DEFAULT, "PETdisk MAX: enabled unit %u (read only)", unit);
    return 0;
}

int petdiskmax_fw_configure(const char *url, void *param)
{
    unsigned int unit = vice_ptr_to_uint(param);
    if (!url || strncmp(url, "http://", 7) || strchr(url, '?')) {
        log_error(LOG_DEFAULT, "PETdisk firmware 2479b4c: expected plain HTTP URL without query");
        return -1;
    }
    if (petdiskmax_configure(url, param)) return -1;
    firmware_mode[unit - 8] = 1;
    log_message(LOG_DEFAULT, "PETdisk MAX: unit %u uses original 2479b4c firmware state machine", unit);
    return 0;
}

int petdiskmax_config_file(const char *path, void *unused)
{
    FILE *fp = fopen(path, "rb");
    char line[512], key[512], value[512], urls[4][72] = {{0}};
    unsigned int i, count = 0;
    int result = -1;
    (void)unused;
    if (!fp) {
        log_error(LOG_DEFAULT, "Cannot read PETDISK.CFG");
        return -1;
    }
    while (fgets(line, sizeof(line), fp)) {
        char *end;
        unsigned long unit;
        if (strlen(line) == sizeof(line) - 1) goto done;
        if (line[0] == '\r' || line[0] == '\n') continue;
        if (petdiskfw_parse_config_line(line, key, value)) goto done;
        // Never log or use Wi-Fi credentials on the host.
        if (!strcmp(key, "ssid") || !strcmp(key, "SSID") ||
            !strcmp(key, "password") || !strcmp(key, "PASSWORD")) continue;
        unit = strtoul(key, &end, 10);
        if (*end || unit < 8 || unit > 11) goto done;
        if (!strcmp(value, "SD0") || !strcmp(value, "SD1")) continue;
        if (!*value || strlen(value) > 63 || strstr(value, "://") ||
            !strchr(value, '/') || urls[unit - 8][0]) goto done;
        snprintf(urls[unit - 8], sizeof(urls[unit - 8]), "http://%s", value);
        count++;
    }
    if (ferror(fp) || !count) goto done;
    for (i = 0; i < 4; i++) {
        if (urls[i][0] && petdiskmax_fw_configure(urls[i], (void *)(uintptr_t)(i + 8))) goto done;
    }
    result = 0;
done:
    fclose(fp);
    if (result) log_error(LOG_DEFAULT, "Invalid PETDISK.CFG: expected network units 8-11 and host/path values");
    return result;
}

int petdiskmax_write_enable(const char *unused, void *param)
{
    unsigned int unit = vice_ptr_to_uint(param);
    (void)unused;
    if (unit < 8 || unit > 11) return -1;
    write_enabled[unit-8] = 1;
    return 0;
}

int petdiskmax_enabled(unsigned int unit)
{
    return unit >= 8 && unit <= 11 && endpoints[unit - 8] != NULL;
}

int petdiskmax_open(vdrive_t *v, const uint8_t *name, unsigned int length, unsigned int sec)
{
    netbuf_t *b = &channels[v->unit - 8][sec];
    char ascii[256];
    unsigned int i;
    int rc;
    clear(b);
    write_name[v->unit-8][sec][0] = 0;
    write_failed[v->unit-8][sec] = 0;
    if (sec == 15 && !length) {
        return SERIAL_OK;
    }
    fsdevice_error(v, CBMDOS_IPE_OK);
    if (sec == 1 || sec == 15) {
        fsdevice_error(v, CBMDOS_IPE_WRITE_PROTECT_ON);
        return SERIAL_ERROR;
    }
    if (!name || !length || length > 255) {
        fsdevice_error(v, CBMDOS_IPE_NOT_FOUND);
        return SERIAL_ERROR;
    }
    for (i = 0; i < length; i++) {
        unsigned char ch = name[i];
        if (ch >= 0xc1 && ch <= 0xda) {
            ch -= 0x80;
        }
        ascii[i] = (char)toupper(ch);
        if (!ch) {
            return SERIAL_ERROR;
        }
    }
    ascii[length] = 0;
    if (firmware_mode[v->unit-8] && write_enabled[v->unit-8] && sec >= 2 && sec < 15) {
        char *comma = strchr(ascii, ',');
        if (comma && (!strcmp(comma, ",S,W") || !strcmp(comma, ",W"))) {
            *comma = 0;
            if (*ascii && strlen(ascii) <= 15 &&
                strspn(ascii, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == strlen(ascii)) {
                strcpy(write_name[v->unit-8][sec], ascii);
                return SERIAL_OK;
            }
        }
        fsdevice_error(v, CBMDOS_IPE_WRITE_PROTECT_ON);
        return SERIAL_ERROR;
    }
    if (firmware_mode[v->unit - 8]) {
        const uint8_t *bytes = NULL;
        size_t size = 0;
        rc = sec != 0 ? -1 : petdiskfw_load(v->unit, endpoints[v->unit - 8], ascii, &bytes, &size);
        if (!rc) rc = append(b, bytes, size, NET_LIMIT);
    } else if (strcmp(ascii, "$") == 0 || strcmp(ascii, "$0") == 0) {
        rc = directory(v->unit, b);
    } else {
        char *p = ascii;
        if (!strncmp(p, "0:", 2)) {
            p += 2;
        }
        rc = download(v->unit, p, b);
    }
    if (rc) {
        clear(b);
        fsdevice_error(v, CBMDOS_IPE_NOT_FOUND);
        return SERIAL_ERROR;
    }
    fsdevice_error(v, CBMDOS_IPE_OK);
    return SERIAL_OK;
}

int petdiskmax_read(vdrive_t *v, uint8_t *data, unsigned int sec)
{
    netbuf_t *b = &channels[v->unit - 8][sec];
    if (sec == 15) {
        return fsdevice_error_get_byte(v, data);
    }
    if (b->pos >= b->size) {
        *data = 0;
        return SERIAL_ERROR;
    }
    *data = b->data[b->pos++];
    return b->pos == b->size ? SERIAL_EOF : SERIAL_OK;
}

int petdiskmax_write(vdrive_t *v, uint8_t data, unsigned int sec)
{
    unsigned int u = v->unit - 8;
    if (write_name[u][sec][0] && !write_failed[u][sec]) {
        if (!append(&channels[u][sec], &data, 1, NET_LIMIT)) return SERIAL_OK;
        write_failed[u][sec] = 1;
    }
    fsdevice_error(v, CBMDOS_IPE_WRITE_PROTECT_ON);
    return SERIAL_ERROR;
}

int petdiskmax_close(vdrive_t *v, unsigned int sec)
{
    unsigned int u = v->unit - 8;
    netbuf_t *b = &channels[u][sec];
    int rc = 0;
    if (write_name[u][sec][0]) {
        rc = write_failed[u][sec] || !b->size ||
            petdiskfw_write(v->unit, endpoints[u], write_name[u][sec], b->data, b->size, sec);
        write_name[u][sec][0] = 0;
        write_failed[u][sec] = 0;
        fsdevice_error(v, rc ? CBMDOS_IPE_WRITE_ERROR_VER : CBMDOS_IPE_OK);
    }
    clear(b);
    return rc ? SERIAL_ERROR : SERIAL_OK;
}

void petdiskmax_shutdown(void)
{
    unsigned int u, ch;
    for (u = 0; u < 4; u++) {
        for (ch = 0; ch < 16; ch++) {
            clear(&channels[u][ch]);
        }
        lib_free(endpoints[u]);
        endpoints[u] = NULL;
    }
    if (curl_started) {
        curl_global_cleanup();
        curl_started = 0;
    }
}
#else
int petdiskmax_write_enable(const char *u, void *p) { (void)u; (void)p; return -1; }
int petdiskmax_configure(const char *url, void *unit) { (void)url; (void)unit; return -1; }
int petdiskmax_fw_configure(const char *url, void *unit) { (void)url; (void)unit; return -1; }
int petdiskmax_config_file(const char *path, void *unused) { (void)path; (void)unused; return -1; }
int petdiskmax_enabled(unsigned int unit) { (void)unit; return 0; }
int petdiskmax_open(vdrive_t *v, const uint8_t *n, unsigned int l, unsigned int s) { (void)v; (void)n; (void)l; (void)s; return SERIAL_ERROR; }
int petdiskmax_read(vdrive_t *v, uint8_t *d, unsigned int s) { (void)v; (void)d; (void)s; return SERIAL_ERROR; }
int petdiskmax_write(vdrive_t *v, uint8_t d, unsigned int s) { (void)v; (void)d; (void)s; return SERIAL_ERROR; }
int petdiskmax_close(vdrive_t *v, unsigned int s) { (void)v; (void)s; return SERIAL_ERROR; }
void petdiskmax_shutdown(void) {}
#endif

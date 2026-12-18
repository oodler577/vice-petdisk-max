/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host adapters for Michael Hill's PETdisk MAX v2 firmware (2479b4c).
 * VICE supplies byte-level IEEE-488 transactions, not GPIO timing.
 */
#include "vice.h"
#include "petdiskfw.h"
#ifdef HAVE_LIBCURL
#include <curl/curl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
extern "C" {
#include "log.h"
}
#define PETDISK_HOST 1
#include "petdisk-firmware/petdisk.cpp"

namespace {
constexpr size_t output_limit = 65536;
constexpr size_t response_limit = 831; // upstream receiveBuffer serialBuffer[832]
struct Bus {
    uint8_t input, address, direction;
    bool atn, eoi, pending, address_pending, output_eoi, failed;
    size_t size, requests, entries;
    uint8_t bytes[output_limit];
};
static Bus bus;
static bool emit(const uint8_t *data, size_t size, bool last)
{
    if (!data || !size || bus.output_eoi || size > output_limit - bus.size) {
        bus.failed = true;
        return false;
    }
    memcpy(bus.bytes + bus.size, data, size);
    bus.size += size;
    bus.output_eoi = last;
    return true;
}
struct Reply {
    uint8_t data[response_limit + 1];
    size_t size;
};
static size_t receive(char *data, size_t size, size_t count, void *context)
{
    Reply *r = static_cast<Reply *>(context);
    if (size && count > (response_limit - r->size) / size) return 0;
    size_t n = size * count;
    memcpy(r->data + r->size, data, n);
    r->size += n;
    return n;
}
static void feed(PETdisk &disk, uint8_t byte, bool atn, bool eoi)
{
    bus.input = byte;
    bus.atn = atn;
    bus.eoi = eoi;
    bus.pending = true;
    disk.loop();
}
static void address(uint8_t unit, uint8_t dir)
{
    bus.address = unit;
    bus.direction = dir;
    bus.address_pending = true;
}
} // namespace

// EEPROM interface: the host supplies bounded host/path strings directly.
void bf_eeprom_read_block(void *block, const void *source, size_t len)
{
    memcpy(block, source, len);
}
void set_led(bool) {}
void hDelayMs(int) {}

namespace bitfixer {
void IEEE488::init() { unlisten(); }
void IEEE488::unlisten() { _unlistened = true; }
bool IEEE488::is_unlistened() { return _unlistened; }
bool IEEE488::get_device_address(uint8_t *dir, uint8_t &primary)
{
    if (!bus.address_pending) return false;
    primary = bus.address;
    *dir = bus.direction;
    bus.address_pending = false;
    return true;
}
void IEEE488::accept_address() { _unlistened = false; }
void IEEE488::reject_address() { _unlistened = true; }
bool IEEE488::get_byte_from_bus(uint8_t &byte)
{
    if (!bus.pending) return false;
    byte = bus.input;
    bus.pending = false;
    return true;
}
bool IEEE488::atn_is_low() { return bus.atn; }
bool IEEE488::eoi_is_low() { return bus.eoi; }
bool IEEE488::acknowledge_bus_byte() { return true; }
void IEEE488::signal_ready_for_data() {}
bool IEEE488::begin_output_start() { return !bus.failed; }
void IEEE488::end_output() {}
bool IEEE488::sendIEEEBytes(uint8_t *data, int size, uint8_t last)
{
    return size > 0 && emit(data, (size_t)size, last != 0);
}
uint8_t IEEE488::sendIEEEByteCheckForATN(uint8_t byte)
{
    return sendIEEEByteCheckForATN2(byte, false);
}
uint8_t IEEE488::sendIEEEByteCheckForATN2(uint8_t byte, bool last)
{
    return emit(&byte, 1, last) ? 0 : TIMEOUT;
}
IEEEBusSignal IEEE488::wait_for_ndac_high_or_atn_low()
{
    return bus.failed ? TIMEOUT : (bus.output_eoi ? ATN : NDAC);
}
uint8_t IEEE488::wait_for_ndac_low_or_atn_low()
{
    return bus.failed ? TIMEOUT : (bus.output_eoi ? ATN : NDAC);
}
void IEEE488::raise_dav_and_eoi() {}

// Replace only HTTP hardware transport. Query construction and directory
// pagination remain in the original NetworkDataSource implementation.
uint8_t *EspHttp::makeRequest(const char *host, int port, const char *url,
                              const char *params, uint8_t *buffer,
                              uint16_t *bufferSize, int *size)
{
    Reply r = {};
    char address_string[320];
    *size = 0;
    *bufferSize = 0;
    if (++bus.requests > 256) {
        bus.failed = true;
        return nullptr;
    }
    int n = snprintf(address_string, sizeof(address_string), "http://%s:%d%s%s",
                     host, port, url, params);
    if (n < 0 || (size_t)n >= sizeof(address_string)) {
        bus.failed = true;
        return nullptr;
    }
    CURL *curl = curl_easy_init();
    if (!curl) { bus.failed = true; return nullptr; }
    curl_easy_setopt(curl, CURLOPT_URL, address_string);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_0);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTP);
#endif
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 3000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 8000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &r);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "VICE-PETdisk-Firmware/2479b4c");
    CURLcode result = curl_easy_perform(curl);
    long status = 0;
    if (result == CURLE_OK) curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    log_message(LOG_DEFAULT, "PETdisk firmware 2479b4c: %s -> %ld (%u bytes)",
                address_string, status, (unsigned int)r.size);
    if (status != 200) {
        // A length lookup may legitimately fail before the firmware tries
        // a filename without its automatically appended extension.
        if (strcmp(params, "&l=1")) bus.failed = true;
        return nullptr;
    }
    if (!strncmp(params, "?d=1", 4)) {
        // The firmware's parser expects newline-separated ASCII entries.
        // Bound directory entries and require an end-of-page empty line.
        if (!r.size || r.data[r.size - 1] != '\n' ||
            (r.size > 1 && r.data[r.size - 2] != '\n')) {
            bus.failed = true;
            return nullptr;
        }
        for (size_t i = 0; i < r.size; ++i) {
            unsigned char c = r.data[i];
            if (c != '\n' && (c < 32 || c > 126)) {
                bus.failed = true; return nullptr;
            }
            if (c == '\n' && i && r.data[i - 1] != '\n' && ++bus.entries > 250) {
                bus.failed = true; return nullptr;
            }
        }
    }
    memcpy(buffer, r.data, r.size);
    buffer[r.size] = 0;
    *size = (int)r.size;
    *bufferSize = (uint16_t)r.size;
    return buffer;
}
uint32_t EspHttp::getSize(const char *host, int port, const char *url,
                          uint8_t *buffer, uint16_t *bufferSize)
{
    int size;
    uint8_t *p = makeRequest(host, port, url, "&l=1", buffer, bufferSize, &size);
    if (!p || !size || !isdigit(*p)) return 0;
    for (int i = 0; i < size; ++i) {
        if (!isdigit(p[i]) && !isspace(p[i])) return 0;
    }
    char *end;
    unsigned long len = strtoul((char *)p, &end, 10);
    while (*end && isspace((unsigned char)*end)) ++end;
    if (*end || len < 2 || len > output_limit) return 0;
    return (uint32_t)len;
}
uint8_t *EspHttp::getRange(const char *host, int port, const char *url,
                           uint32_t start, uint32_t end, uint8_t *buffer,
                           uint16_t *bufferSize, int *size)
{
    char params[48];
    snprintf(params, sizeof(params), "&s=%u&e=%u", (unsigned int)start, (unsigned int)end);
    uint8_t *p = makeRequest(host, port, url, params, buffer, bufferSize, size);
    if (!p || end <= start || (uint32_t)*size != end - start) {
        bus.failed = true;
        return nullptr;
    }
    return p;
}
bool EspHttp::postBlock(char *host, int port, char *url, char *params,
                        uint8_t *buffer, uint16_t *, int numBytes)
{
    // Match the pinned ESP32 implementation: PUT, base64 body, b64=1.
    if (bus.failed || numBytes < 1 || numBytes > 512 || ++bus.requests > 256) {
        bus.failed = true;
        return false;
    }
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const uint8_t *data = reinterpret_cast<const uint8_t *>(reinterpret_cast<urlInfo *>(buffer)->blockData);
    char encoded[685], address_string[320];
    size_t pos = 0;
    for (int i = 0; i < numBytes; i += 3) {
        unsigned a = data[i], b = i + 1 < numBytes ? data[i+1] : 0,
                 c = i + 2 < numBytes ? data[i+2] : 0;
        encoded[pos++] = alphabet[a >> 2];
        encoded[pos++] = alphabet[((a & 3) << 4) | (b >> 4)];
        encoded[pos++] = i + 1 < numBytes ? alphabet[((b & 15) << 2) | (c >> 6)] : '=';
        encoded[pos++] = i + 2 < numBytes ? alphabet[c & 63] : '=';
    }
    int n = snprintf(address_string, sizeof(address_string), "http://%s:%d%s%s&b64=1",
                     host, port, url, params);
    if (n < 0 || (size_t)n >= sizeof(address_string)) {
        bus.failed = true; return false;
    }
    Reply r = {};
    CURL *curl = curl_easy_init();
    if (!curl) { bus.failed = true; return false; }
    curl_easy_setopt(curl, CURLOPT_URL, address_string);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, (long)CURL_HTTP_VERSION_1_0);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTP);
#endif
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, encoded);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)pos);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 3000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 8000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &r);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "VICE-PETdisk-Firmware/2479b4c");
    CURLcode result = curl_easy_perform(curl);
    long status = 0;
    if (result == CURLE_OK) curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(curl);
    log_message(LOG_DEFAULT, "PETdisk firmware PUT -> %ld (%d bytes)", status, numBytes);
    if (result != CURLE_OK || status != 200) bus.failed = true;
    return !bus.failed;
}
} // namespace bitfixer

extern "C" int petdiskfw_parse_config_line(const char *line, char *key, char *value)
{
    // Caller supplies two buffers of at least 512 bytes. Bound the original
    // parser's input before using it; it has no size parameters.
    if (!line || strlen(line) >= 512) return -1;
    return parseCSVLine(line, key, value) ? 0 : -1;
}

static int transfer(unsigned int unit, const char *endpoint, const char *name,
                    const uint8_t **data, size_t *size, const uint8_t *input,
                    size_t input_size, unsigned int sec)
{
    *data = nullptr;
    *size = 0;
    if (!endpoint || !name || unit < 8 || unit > 11 ||
        !*name || strlen(name) > 16) return -1;
    // receiveBuffer.fileName starts 43 bytes before the original progname.
    // Preserve the firmware's fixed layout even when spaces are URL escaped.
    size_t escaped_length = 4; // appended .PRG
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p) {
        if (!(isalnum(*p) || strchr(" $._-:", *p))) return -1;
        escaped_length += (*p == ' ' || *p == ':' || *p == '$') ? 3 : 1;
    }
    if (escaped_length >= 43) return -1;
    if (name[0] == '$' && strcmp(name, "$")) return -1; // no CD/mount yet
    if (input && (sec < 2 || sec > 14 || !input_size || input_size > output_limit ||
                  strlen(name) > 15 || strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != strlen(name)))
        return -1;
    CURLU *url = curl_url();
    if (!url) return -1;
    char *scheme = nullptr, *host = nullptr, *path = nullptr, *port_s = nullptr,
         *query = nullptr;
    bool valid = curl_url_set(url, CURLUPART_URL, endpoint, 0) == CURLUE_OK &&
        curl_url_get(url, CURLUPART_SCHEME, &scheme, 0) == CURLUE_OK &&
        !strcmp(scheme, "http") &&
        curl_url_get(url, CURLUPART_HOST, &host, 0) == CURLUE_OK &&
        curl_url_get(url, CURLUPART_PATH, &path, 0) == CURLUE_OK &&
        strlen(host) < 64 && strlen(path) < 64 &&
        curl_url_get(url, CURLUPART_PORT, &port_s, CURLU_DEFAULT_PORT) == CURLUE_OK &&
        curl_url_get(url, CURLUPART_QUERY, &query, 0) == CURLUE_NO_QUERY;
    if (valid) {
        memset(&bus, 0, sizeof(bus));
        memset(_buffer, 0, sizeof(_buffer));
        _bufferSize = 0;
        bitfixer::EspHttp http;
        bitfixer::NetworkDataSource source;
        D64DataSource d64;
        bitfixer::IEEE488 ieee;
        PETdisk disk;
        source.initWithParams(&http, _buffer, &_bufferSize);
        source.setUrlData(host, (int)strlen(host), atoi(port_s), path, (int)strlen(path));
        disk.hostInit(&source, &d64, &ieee, (uint8_t)unit);
        if (input) {
            // Whole sequential channel transaction, from OPEN through CLOSE.
            // Only the hardware adapters are synthetic; the firmware performs
            // filename parsing, buffering and the actual PUT query construction.
            char filename[21];
            snprintf(filename, sizeof(filename), "%s,S,W", name);
            size_t len = strlen(filename);
            address((uint8_t)unit, LISTEN);
            feed(disk, (uint8_t)(0xf0 | sec), true, false);
            for (size_t i = 0; i < len; ++i) feed(disk, filename[i], false, i+1 == len);
            feed(disk, UNLISTEN, true, false);
            address((uint8_t)unit, LISTEN);
            feed(disk, (uint8_t)(0x60 | sec), true, false);
            for (size_t i = 0; i < input_size && !bus.failed; ++i)
                feed(disk, input[i], false, i+1 == input_size);
            if (!bus.failed) {
                feed(disk, UNLISTEN, true, false);
                address((uint8_t)unit, LISTEN);
                feed(disk, (uint8_t)(0xe0 | sec), true, false);
            }
            if (!bus.failed && bus.requests) *data = bus.bytes;
        } else {
        address((uint8_t)unit, LISTEN);
        feed(disk, PET_LOAD_FNAME_ADDR, true, false);
        size_t len = strlen(name);
        for (size_t i = 0; i < len; ++i) feed(disk, (uint8_t)name[i], false, i + 1 == len);
        feed(disk, UNLISTEN, true, false);
        address((uint8_t)unit, TALK);
        feed(disk, PET_READ_CMD_ADDR, true, false);
        if (bus.output_eoi && !bus.failed && bus.size >= 2) {
            *data = bus.bytes;
            *size = bus.size;
        }
        }
    }
    curl_free(scheme); curl_free(host); curl_free(path); curl_free(port_s); curl_free(query);
    curl_url_cleanup(url);
    return *data ? 0 : -1;
}
extern "C" int petdiskfw_load(unsigned int unit, const char *endpoint, const char *name,
                               const uint8_t **data, size_t *size)
{
    return transfer(unit, endpoint, name, data, size, nullptr, 0, 0);
}
extern "C" int petdiskfw_write(unsigned int unit, const char *endpoint, const char *name,
                                const uint8_t *input, size_t size, unsigned int sec)
{
    const uint8_t *dummy;
    size_t unused;
    if (!input) return -1;
    return transfer(unit, endpoint, name, &dummy, &unused, input, size, sec);
}
#else
extern "C" int petdiskfw_write(unsigned int, const char *, const char *, const uint8_t *, size_t, unsigned int) { return -1; }
extern "C" int petdiskfw_parse_config_line(const char *, char *, char *) { return -1; }
extern "C" int petdiskfw_load(unsigned int, const char *, const char *, const uint8_t **, size_t *) { return -1; }
#endif

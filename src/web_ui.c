#include "web_ui.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_spiffs.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/constant_time.h"
#include "mbedtls/md.h"
#include "nvs.h"
#include "bridge.h"
#include "captive_dns.h"
#include "debug_log.h"
#include "flap.h"
#include "hub.h"
#include "hub_config.h"
#include "ota.h"
#include "session.h"

#define FORM_MAX 4096
#define AP_URL   "http://192.168.4.1/"    // default address of the ESP-IDF access point

static const char *TAG = "web";
static bool s_ap_mode;

// ---- pages (data/, their own SPIFFS partition: "storage" in partitions.csv) ----

#define ASSETS_BASE "/data"

// Mounts the pages' partition. Call once, before the first request (main.c).
void web_assets_mount(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = ASSETS_BASE,
        .partition_label = "storage",
        .max_files = 3,
        .format_if_mount_failed = true,
    };
    esp_err_t err = esp_vfs_spiffs_register(&conf);
    if (err != ESP_OK) ESP_LOGE(TAG, "SPIFFS mount failed (%s)", esp_err_to_name(err));
}

// A {{NAME}} placeholder of a page and the text that replaces it.
typedef struct {
    const char *name;
    const char *value;
} var_t;

static void send_text(httpd_req_t *r, const char *s, size_t len)
{
    if (len) httpd_resp_send_chunk(r, s, (ssize_t)len);    // an empty chunk would end the response
}

// HTML-escaped text (element content or quoted attribute).
static void send_escaped(httpd_req_t *r, const char *s)
{
    while (*s) {
        size_t n = strcspn(s, "&<>\"'");
        send_text(r, s, n);
        s += n;
        if (!*s) break;
        const char *e = *s == '&' ? "&amp;" : *s == '<' ? "&lt;" : *s == '>' ? "&gt;" : *s == '"' ? "&quot;" : "&#39;";
        send_text(r, e, strlen(e));
        s++;
    }
}

// The whole content of a page asset (data/<name>), null-terminated so {{...}} can be found in
// it with plain string functions. Caller frees it. NULL if the file cannot be read.
static char *read_whole(const char *name)
{
    char path[48];
    snprintf(path, sizeof path, ASSETS_BASE "/%s", name);
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = len >= 0 ? malloc((size_t)len + 1) : NULL;
    if (buf) {
        buf[fread(buf, 1, (size_t)len, f)] = 0;    // what was read, if it is less
    }
    fclose(f);
    return buf;
}

// No other site may show a page of the hub in a frame: a click there, meant for something else,
// would act as the one signed in, and pass same_origin().
static void page_headers(httpd_req_t *r)
{
    httpd_resp_set_hdr(r, "X-Frame-Options", "SAMEORIGIN");
    httpd_resp_set_hdr(r, "Content-Security-Policy", "frame-ancestors 'self'");
    httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
}

// Sends a page asset (data/<name>), replacing its placeholders. Values are always escaped.
static esp_err_t send_page(httpd_req_t *r, const char *name, const var_t *vars, size_t count)
{
    char *page = read_whole(name);
    if (!page) return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "Asset missing");
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    page_headers(r);
    const char *p = page;
    const char *open;
    while ((open = strstr(p, "{{")) != NULL) {
        const char *close = strstr(open + 2, "}}");
        if (!close) break;
        send_text(r, p, (size_t)(open - p));
        size_t len = (size_t)(close - open - 2);
        for (size_t i = 0; i < count; i++) {
            if (strlen(vars[i].name) == len && !memcmp(vars[i].name, open + 2, len)) {
                send_escaped(r, vars[i].value);
                break;
            }
        }
        p = close + 2;
    }
    send_text(r, p, strlen(p));
    free(page);
    return httpd_resp_send_chunk(r, NULL, 0);
}

// Sends a page asset (data/<name>) as-is, streamed in chunks (no placeholder, so no need to
// hold it all in memory at once as send_page does). tools/pack_web.py leaves it compressed, as
// <name>.gz; an image built from data/ itself has it plain.
static esp_err_t send_file(httpd_req_t *r, const char *type, const char *name)
{
    char path[48];
    snprintf(path, sizeof path, ASSETS_BASE "/%s.gz", name);
    FILE *f = fopen(path, "r");
    bool packed = f != NULL;
    if (!packed) {
        snprintf(path, sizeof path, ASSETS_BASE "/%s", name);
        f = fopen(path, "r");
    }
    if (!f) return httpd_resp_send_err(r, HTTPD_404_NOT_FOUND, "Asset missing");
    httpd_resp_set_type(r, type);
    if (packed) httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(r, "Cache-Control", "no-cache");    // may change with a firmware update
    page_headers(r);
    char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) httpd_resp_send_chunk(r, buf, (ssize_t)n);
    fclose(f);
    return httpd_resp_send_chunk(r, NULL, 0);
}

static esp_err_t style_get(httpd_req_t *r)
{
    return send_file(r, "text/css; charset=utf-8", "style.css");
}

static esp_err_t script_get(httpd_req_t *r)
{
    return send_file(r, "application/javascript; charset=utf-8", "app.js");
}

static esp_err_t lang_get(httpd_req_t *r)
{
    return send_file(r, "application/javascript; charset=utf-8", "lang.js");
}

static esp_err_t menu_get(httpd_req_t *r)
{
    return send_file(r, "application/javascript; charset=utf-8", "menu.js");
}

// A short message; with refresh > 0 the browser returns to "/" after that many seconds.
static esp_err_t message(httpd_req_t *r, const char *status, const char *title, const char *text, int refresh)
{
    char count[8];
    snprintf(count, sizeof count, "%d", refresh);
    const var_t vars[] = {
        { "TITLE", title },
        { "MESSAGE", text },
        { "COUNT", count },
        { "WAIT_HIDDEN", refresh ? "" : "hidden" },
        { "BACK_HIDDEN", refresh ? "hidden" : "" },
    };
    httpd_resp_set_status(r, status);
    return send_page(r, "message.html", vars, sizeof vars / sizeof vars[0]);
}

// ---- security ----

#define WRONG_PASSWORD_MS 500    // the wait after a wrong password: the server answers one request at a time
#define SECRET_KEY "sess"          // NVS key

static uint8_t s_secret[32];      // of the sign-ins (session.h), made once and kept over restarts

// Call with the radio on, which the random numbers take their entropy from.
static void load_secret(void)
{
    nvs_handle_t h;
    size_t len = sizeof s_secret;
    bool open = nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK;
    if (open && nvs_get_blob(h, SECRET_KEY, s_secret, &len) == ESP_OK && len == sizeof s_secret) {
        nvs_close(h);
        return;
    }
    esp_fill_random(s_secret, sizeof s_secret);
    if (!open) return;    // the sign-ins then last until the next restart
    nvs_set_blob(h, SECRET_KEY, s_secret, sizeof s_secret);
    nvs_commit(h);
    nvs_close(h);
}

static bool session_mac(int64_t expiry, uint8_t mac[SESSION_MAC_LEN])
{
    char text[24 + sizeof g_cfg.ota_pass];
    int n = snprintf(text, sizeof text, "%lld|%s", (long long)expiry, g_cfg.ota_pass);
    return mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), s_secret, sizeof s_secret,
                           (const unsigned char *)text, (size_t)n, mac) == 0;
}

// Whether the browser is signed in. On first use there is no password yet, and everything is open.
static bool signed_in(httpd_req_t *r)
{
    if (!g_cfg.ota_pass[0]) return true;
    char token[SESSION_TOKEN + 1];
    size_t len = sizeof token;
    int64_t expiry;
    uint8_t got[SESSION_MAC_LEN], expected[SESSION_MAC_LEN];
    return httpd_req_get_cookie_val(r, SESSION_COOKIE, token, &len) == ESP_OK && session_parse(token, &expiry, got) &&
           session_mac(expiry, expected) && !mbedtls_ct_memcmp(got, expected, sizeof got) &&
           session_fresh(expiry, time(NULL));
}

static esp_err_t go_to(httpd_req_t *r, const char *where)
{
    httpd_resp_set_status(r, "303 See Other");
    httpd_resp_set_hdr(r, "Location", where);
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_send(r, NULL, 0);
}

// Answers the request itself when refused: leads a page to the sign-in, and tells a script 401. Also
// asked by the setup access point once a password is set: it opens again after an outage of the
// Wi-Fi, to anybody in range.
static bool authorized(httpd_req_t *r)
{
    if (signed_in(r)) return true;
    char accept[160] = "";
    httpd_req_get_hdr_value_str(r, "Accept", accept, sizeof accept);    // cut if longer, the type is first
    if (strstr(accept, "text/html")) {
        go_to(r, "/login");
    } else {
        httpd_resp_set_status(r, "401 Unauthorized");
        httpd_resp_set_type(r, "text/plain; charset=utf-8");
        httpd_resp_sendstr(r, "Nicht angemeldet");
    }
    return false;
}

// Refuse POSTs sent by another web site.
static bool same_origin(httpd_req_t *r)
{
    char origin[96] = "", host[80] = "";
    esp_err_t e = httpd_req_get_hdr_value_str(r, "Origin", origin, sizeof origin);
    if (e == ESP_ERR_NOT_FOUND) return true;
    const char *p = e == ESP_OK ? strstr(origin, "://") : NULL;
    if (p && httpd_req_get_hdr_value_str(r, "Host", host, sizeof host) == ESP_OK && !strcmp(p + 3, host)) return true;
    httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "Cross-origin request refused");
    return false;
}

static void restart_soon(void)
{
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
}

// ---- firmware update from the browser ----

// The image (the application .bin) as the raw body of the request, from the configuration
// page: written to the other application partition, which boots next if it is a firmware of
// this project. The settings are kept.
static esp_err_t update_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    if (!g_cfg.ota_pass[0]) {    // authorized() lets everybody in then: refused, as ArduinoOTA does
        httpd_resp_set_status(r, "403 Forbidden");
        return httpd_resp_sendstr(r, "Zuerst ein OTA-Passwort setzen");
    }
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (!part || r->content_len == 0 || r->content_len > part->size) {
        httpd_resp_set_status(r, "400 Bad Request");
        return httpd_resp_sendstr(r, "Kein Firmware-Image in passender Grösse");
    }
    esp_ota_handle_t h = 0;
    if (esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &h) != ESP_OK) {
        httpd_resp_set_status(r, "500 Internal Server Error");
        return httpd_resp_sendstr(r, "Das Update lässt sich nicht starten");
    }
    static char buf[2048];
    const char *error = NULL;
    size_t got = 0;
    int timeouts = 0;
    while (!error && got < r->content_len) {
        size_t want = r->content_len - got < sizeof buf ? r->content_len - got : sizeof buf;
        int n = httpd_req_recv(r, buf, want);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) continue;
        if (n <= 0) error = "Übertragung unterbrochen";
        else if (esp_ota_write(h, buf, (size_t)n) != ESP_OK) error = "Kein Firmware-Image";
        else got += (size_t)n;
    }
    esp_app_desc_t desc;
    if (error) {
        esp_ota_abort(h);
    } else if (esp_ota_end(h) != ESP_OK) {
        error = "Ungültiges Firmware-Image";
    } else if (esp_ota_get_partition_description(part, &desc) != ESP_OK ||
               strcmp(desc.project_name, esp_app_get_description()->project_name) != 0) {
        error = "Firmware eines anderen Projekts";
    } else if (esp_ota_set_boot_partition(part) != ESP_OK) {
        error = "Die neue Firmware lässt sich nicht aktivieren";
    }
    if (error) {
        ESP_LOGW(TAG, "browser update refused: %s", error);
        httpd_resp_set_status(r, "400 Bad Request");
        return httpd_resp_sendstr(r, error);
    }
    ESP_LOGI(TAG, "browser update: %u bytes, restarting", (unsigned)got);
    httpd_resp_sendstr(r, "Aktualisiert: Der Hub startet mit der neuen Firmware");
    restart_soon();
    return ESP_OK;
}

// ---- status page ----

// A JSON object sent as it is built: the tree of the whole status, and its text next to it, took
// more than this heap can spare. Members are added to o with cJSON as usual, and json_flush
// sends then frees them, so only the ones added since the last flush are ever in memory.
typedef struct {
    httpd_req_t *r;
    cJSON *o;           // members not sent yet
    bool started;       // a member was sent: the next one needs a comma
    bool failed;        // out of memory, or the client left: nothing more is sent
    size_t len;
    char buf[512];      // groups the small pieces, each chunk costing a few packets
} json_stream_t;

static void json_push(json_stream_t *js)
{
    if (js->len && !js->failed && httpd_resp_send_chunk(js->r, js->buf, (ssize_t)js->len) != ESP_OK) js->failed = true;
    js->len = 0;
}

static void json_write(json_stream_t *js, const char *s)
{
    for (size_t left = strlen(s); left && !js->failed;) {
        size_t n = sizeof js->buf - js->len;
        if (n > left) n = left;
        memcpy(js->buf + js->len, s, n);
        js->len += n;
        s += n;
        left -= n;
        if (js->len == sizeof js->buf) json_push(js);
    }
}

// Writes and frees a value.
static void json_value(json_stream_t *js, cJSON *item)
{
    char *text = js->failed ? NULL : cJSON_PrintUnformatted(item);
    cJSON_Delete(item);
    if (text) json_write(js, text);
    else js->failed = true;
    cJSON_free(text);
}

// The name of the next member (one of this file: nothing to escape in it).
static void json_key(json_stream_t *js, const char *key)
{
    json_write(js, js->started ? ",\"" : "{\"");
    json_write(js, key);
    json_write(js, "\":");
    js->started = true;
}

// Sends the members added to js->o so far. The objects they hold must be complete.
static void json_flush(json_stream_t *js)
{
    while (js->o->child) {
        cJSON *item = cJSON_DetachItemViaPointer(js->o, js->o->child);
        json_key(js, item->string);
        json_value(js, item);
    }
}

static void add_opt_string(cJSON *o, const char *key, const char *value)
{
    if (value && value[0]) cJSON_AddStringToObject(o, key, value);
    else cJSON_AddNullToObject(o, key);
}

// A change on its way to the flap, null without one, and why the latest one failed.
static void add_change(cJSON *o, const char *key, flap_change_t change, const char *to,
                       const char *failed_key, const char *failure)
{
    if (change == FLAP_CHANGE_NONE) {
        cJSON_AddNullToObject(o, key);
    } else {
        cJSON *c = cJSON_AddObjectToObject(o, key);
        add_opt_string(c, "to", to);
        cJSON_AddStringToObject(c, "step", flap_change_name(change));
    }
    add_opt_string(o, failed_key, failure);
}

static void add_hhmm(cJSON *o, const char *key, unsigned minutes)
{
    char text[6];
    flap_format_hhmm(minutes, text);
    cJSON_AddStringToObject(o, key, text);
}

// Records of the long reports, newest first, but those without a chip.
// Written one by one: they are most of the status.
static void send_passages(json_stream_t *js, const flap_t *f)
{
    json_flush(js);
    json_key(js, "passages");
    json_write(js, "[");
    bool first = true;
    for (uint32_t i = 0; i < FLAP_PASSAGES && i < f->passage_id; i++) {
        const flap_passage_t *p = &f->passages[(f->passage_id - 1 - i) % FLAP_PASSAGES];
        if (flap_passage_slot(f, p) == FLAP_NOT_A_PET) continue;
        if (!first) json_write(js, ",");
        first = false;
        json_value(js, bridge_passage_json(f, p));
    }
    json_write(js, "]");
}

static void add_frame_hex(cJSON *o, const char *key, const uint8_t *bytes, size_t n)
{
    char text[2 * CAPTURE_FRAME_MAX + 1];
    if (n > CAPTURE_FRAME_MAX) n = CAPTURE_FRAME_MAX;
    rec_to_hex(bytes, n, text);
    cJSON_AddStringToObject(o, key, text);
}

// The frames frozen by a capture armed on the listening page: a command of a hub, the report
// answering it and its acknowledgement, kept whole however long the check-in cycle runs.
static void send_capture(json_stream_t *js, const flap_t *f)
{
    capture_frame_t frames[CAPTURE_FRAMES];
    bool armed;
    int n = hub_capture(frames, CAPTURE_FRAMES, &armed);
    json_flush(js);
    json_key(js, "capture");
    json_write(js, armed ? "{\"armed\":true,\"frames\":[" : "{\"armed\":false,\"frames\":[");
    for (int i = 0; i < n; i++) {
        cJSON *entry = cJSON_CreateObject();
        cJSON_AddStringToObject(entry, "tag", frames[i].tag);
        add_frame_hex(entry, "hex", frames[i].bytes, frames[i].len);
        cJSON_AddNumberToObject(entry, "len", (double)frames[i].len);
        if (i) json_write(js, ",");
        json_value(js, entry);
    }
    json_write(js, "],\"solved\":");
    json_value(js, f->deep.status[0] ? cJSON_CreateString(f->deep.status) : cJSON_CreateNull());
    json_write(js, "}");
}

// "12:34:..." with colons, in the order of the bytes on air.
static void format_address(char out[24], const uint8_t a[8])
{
    for (int i = 0; i < 8; i++) snprintf(out + 3 * i, i < 7 ? 4 : 3, i < 7 ? "%02x:" : "%02x", a[i]);
}

// The radio address of this hub, and what listening has heard: the flap and every hub.
static void add_listening(cJSON *o)
{
    char text[24];
    uint8_t a[8], standard[8];
    hub_get_address(a);
    hub_default_address(standard);
    format_address(text, a);
    cJSON_AddStringToObject(o, "hub_address", text);
    cJSON_AddBoolToObject(o, "hub_address_default", !memcmp(a, standard, 8));
    if (hub_get_listen_filter(a)) {
        format_address(text, a);
        cJSON_AddStringToObject(o, "listen_filter", text);
    } else {
        cJSON_AddNullToObject(o, "listen_filter");
    }
    listen_peer_t peers[LISTEN_PEERS];
    int n = hub_heard(peers, LISTEN_PEERS);
    cJSON *list = cJSON_AddArrayToObject(o, "heard");
    for (int i = 0; i < n; i++) {
        cJSON *p = cJSON_CreateObject();
        format_address(text, peers[i].addr);
        cJSON_AddStringToObject(p, "address", text);
        cJSON_AddStringToObject(p, "role", peers[i].role == LISTEN_ROLE_FLAP ? "flap" : peers[i].role == LISTEN_ROLE_HUB ? "hub" : "unknown");
        cJSON_AddNumberToObject(p, "frames", peers[i].frames);
        cJSON_AddNumberToObject(p, "last", (double)peers[i].last);
        cJSON_AddItemToArray(list, p);
    }
}

// Read without a password: whether a key is known, never its bytes.
static void send_status(json_stream_t *js, const bridge_status_t *s)
{
    const flap_t *f = &s->flap;
    cJSON *o = js->o;
    cJSON_AddStringToObject(o, "firmware", esp_app_get_description()->version);
    cJSON_AddStringToObject(o, "firmware_built", HUB_BUILT);    // UTC, set by src/CMakeLists.txt
    cJSON_AddBoolToObject(o, "listening", hub_listening());
    add_listening(o);
    send_capture(js, f);
    // the heap is small: shown to keep an eye on it
    cJSON *heap = cJSON_AddObjectToObject(o, "heap");
    cJSON_AddNumberToObject(heap, "free", esp_get_free_heap_size());
    cJSON_AddNumberToObject(heap, "lowest", esp_get_minimum_free_heap_size());
    add_opt_string(o, "time", s->time_valid ? s->time : NULL);
    cJSON_AddStringToObject(o, "mqtt", !g_cfg.mqtt_host[0] ? "not_configured"
                                       : s->mqtt_connected ? "connected" : "disconnected");
    json_flush(js);
    if (f->st.active >= 0) {
        const flap_session_t *session = &f->st.sessions[f->st.active];
        char id[5];
        snprintf(id, sizeof id, "%02x%02x", session->hdr[0], session->hdr[1]);
        cJSON *so = cJSON_AddObjectToObject(o, "session");
        cJSON_AddStringToObject(so, "id", id);
        cJSON_AddBoolToObject(so, "verified", session->verified);
    } else {
        cJSON_AddNullToObject(o, "session");
    }
    json_flush(js);
    const rec_key_t *key = &f->st.records.key;
    if (key->valid) {
        char id[5];
        snprintf(id, sizeof id, "%02x%02x", key->hdr[0], key->hdr[1]);
        cJSON *command_key = cJSON_AddObjectToObject(o, "command_key");
        cJSON_AddStringToObject(command_key, "session", id);
        cJSON_AddBoolToObject(command_key, "ready", flap_command_key_ready(f));
    } else {
        cJSON_AddNullToObject(o, "command_key");
    }
    char search[80];
    flap_key_search(f, search, sizeof search);
    cJSON_AddStringToObject(o, "key_search", search);
    json_flush(js);
    add_opt_string(o, "chip_reading", f->list.status);
    add_opt_string(o, "time_set", f->time_set.status);
    if (f->record_clock.flap_utc) {
        // the time of the latest report of the flap, and how far it is from the hub when heard
        char when[24];
        time_t at = (time_t)f->record_clock.flap_utc;
        struct tm tm;
        gmtime_r(&at, &tm);
        strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tm);
        cJSON *rc = cJSON_AddObjectToObject(o, "record_clock");
        cJSON_AddStringToObject(rc, "utc", when);
        cJSON_AddNumberToObject(rc, "offset_s", (double)(f->record_clock.flap_utc - f->record_clock.heard_utc));
    } else {
        cJSON_AddNullToObject(o, "record_clock");
    }
    cJSON *clock = cJSON_AddObjectToObject(o, "flap_clock");
    add_opt_string(clock, "synced_at", f->clock.synced ? f->clock.synced_at : NULL);
    cJSON_AddBoolToObject(clock, "key_proven", flap_key_proven(f));
    // A records flap sets its clock over records, not the registers the sync above writes, so its
    // synced flag never turns. Take the clock as set when the flap's own reports put its time within
    // two minutes of the hub (the offset is the report's age plus the send delay, about 11 s here).
    int64_t rc_off = f->record_clock.flap_utc ? f->record_clock.flap_utc - f->record_clock.heard_utc : 0;
    bool rec_confirmed = f->record_clock.flap_utc && rc_off > -120 && rc_off < 120;
    cJSON_AddBoolToObject(clock, "record_confirmed", rec_confirmed);
    cJSON_AddStringToObject(o, "lock_mode", flap_lock_name(flap_reported_lock(f)));
    cJSON_AddStringToObject(o, "flap_mode", flap_lock_name(f->st.lock_mode));
    int to = -1;
    flap_change_t change = flap_lock_change(f, &to);
    add_change(o, "lock_change", change, to < 0 ? NULL : flap_lock_name(to), "lock_failed", flap_lock_failure(f));
    cJSON_AddStringToObject(o, "command_status", f->cmd_status);
    cJSON_AddBoolToObject(o, "refuses_commands", flap_refuses_commands(f));
    char key_assign[96];
    flap_assign_status(f, key_assign, sizeof key_assign);
    if (key_assign[0]) cJSON_AddStringToObject(o, "key_assign", key_assign);
    cJSON_AddBoolToObject(o, "key_assign_busy", flap_assign_busy(f));
    json_flush(js);
    cJSON *curfew = cJSON_AddObjectToObject(o, "curfew");
    cJSON_AddBoolToObject(curfew, "offered", flap_curfew_offered(f, g_cfg.curfew_shown));
    cJSON_AddBoolToObject(curfew, "enabled", flap_curfew_enabled(f));
    add_hhmm(curfew, "lock_at", f->cfg.fallback_lock_min);
    add_hhmm(curfew, "unlock_at", f->cfg.fallback_unlock_min);
    cJSON *more = cJSON_AddArrayToObject(curfew, "more");    // the other windows, null when unused
    for (int i = 0; i < FLAP_CURFEW_EXTRA; i++) {
        if (!f->cfg.extra[i].on) {
            cJSON_AddItemToArray(more, cJSON_CreateNull());
            continue;
        }
        cJSON *w = cJSON_CreateObject();
        add_hhmm(w, "lock_at", f->cfg.extra[i].lock_min);
        add_hhmm(w, "unlock_at", f->cfg.extra[i].unlock_min);
        cJSON_AddItemToArray(more, w);
    }
    if (f->cfg.held_known) {    // the four windows of a flap using records, null when not used
        cJSON *held = cJSON_AddArrayToObject(curfew, "windows");
        for (int i = 0; i < FLAP_CURFEW_HELD; i++) {
            if (!f->cfg.held[i].used) {
                cJSON_AddItemToArray(held, cJSON_CreateNull());
                continue;
            }
            cJSON *w = cJSON_CreateObject();
            add_hhmm(w, "lock_at", f->cfg.held[i].lock_min);
            add_hhmm(w, "unlock_at", f->cfg.held[i].unlock_min);
            cJSON_AddBoolToObject(w, "on", f->cfg.held[i].on);
            cJSON_AddItemToArray(held, w);
        }
    } else {
        cJSON_AddNullToObject(curfew, "windows");
    }
    if (f->st.curfew.valid) {    // the times the flap keeps itself
        cJSON *own = cJSON_AddObjectToObject(curfew, "flap");
        add_hhmm(own, "lock_at", f->st.curfew.lock_min);
        add_hhmm(own, "unlock_at", f->st.curfew.unlock_min);
    } else {
        cJSON_AddNullToObject(curfew, "flap");
    }
    json_flush(js);
    if (f->curfew_read.got) {    // rec_read_curfew's result of the last state 0x12 answered
        cJSON *mem = cJSON_AddArrayToObject(o, "curfew_memory");
        for (int i = 0; i < 4; i++) {
            rec_curfew_entry_t shown = f->curfew_read.entries[i];
            rec_curfew_shift(&shown, bridge_utc_offset_min());    // UTC on the air, local here
            const rec_curfew_entry_t *e = &shown;
            uint8_t reach = f->curfew_read.reach[i];
            cJSON *w = cJSON_CreateObject();
            cJSON_AddNumberToObject(w, "reach", reach);
            if (reach >= 2) {
                cJSON *start = cJSON_AddObjectToObject(w, "start");
                cJSON_AddNumberToObject(start, "hour", e->start_hour);
                cJSON_AddNumberToObject(start, "minute", e->start_min);
            } else {
                cJSON_AddNullToObject(w, "start");
            }
            if (reach >= 6) {
                cJSON *end = cJSON_AddObjectToObject(w, "end");
                cJSON_AddNumberToObject(end, "hour", e->end_hour);
                cJSON_AddNumberToObject(end, "minute", e->end_min);
            } else {
                cJSON_AddNullToObject(w, "end");
            }
            if (reach >= 9) cJSON_AddBoolToObject(w, "on", e->on);
            else cJSON_AddNullToObject(w, "on");
            cJSON_AddItemToArray(mem, w);
        }
    } else {
        cJSON_AddNullToObject(o, "curfew_memory");
    }
    json_flush(js);
    add_opt_string(o, "curfew_read_status", f->curfew_read.status);
    add_opt_string(o, "curfew_resolve_status", f->curfew_resolve.status);
    // whether writing window i now would use its real keystream, not a guess (flap.h)
    cJSON *write = cJSON_AddObjectToObject(o, "curfew_write");
    cJSON *verified = cJSON_AddArrayToObject(write, "verified");
    for (int i = 0; i < 4; i++) cJSON_AddItemToArray(verified, cJSON_CreateBool(flap_curfew_entry_verified(f, i)));
    add_opt_string(write, "status", f->curfew_write.status);
    json_flush(js);
    if (f->st.battery.valid) {
        cJSON *battery = cJSON_AddObjectToObject(o, "battery");
        cJSON_AddNumberToObject(battery, "volts", flap_battery_volts(f));
        cJSON_AddNumberToObject(battery, "pct", flap_battery_pct(f));
    } else {
        cJSON_AddNullToObject(o, "battery");
    }
    int dbm;
    if (hub_flap_signal(&dbm)) cJSON_AddNumberToObject(o, "signal", dbm);
    else cJSON_AddNullToObject(o, "signal");
    int channel;
    if (hub_wifi_signal(&dbm, &channel)) {
        cJSON *wifi = cJSON_AddObjectToObject(o, "wifi");
        cJSON_AddNumberToObject(wifi, "signal", dbm);
        cJSON_AddNumberToObject(wifi, "channel", channel);
    } else {
        cJSON_AddNullToObject(o, "wifi");
    }
    char event[80] = "";
    if (f->st.has_event) flap_format_event(f, &f->st.last_event, event, sizeof event);
    add_opt_string(o, "last_event", event);
    json_flush(js);
    cJSON *pets = cJSON_AddArrayToObject(o, "pets");
    for (int i = 0; i < FLAP_MAX_PETS; i++) {
        if (!flap_pet_known(f, i + 1)) continue;
        char name[FLAP_NAME_LEN];
        flap_pet_name(f, i + 1, name, sizeof name);
        cJSON *pet = cJSON_CreateObject();
        cJSON_AddNumberToObject(pet, "slot", i + 1);
        cJSON_AddStringToObject(pet, "name", name);
        cJSON_AddStringToObject(pet, "location", flap_location_name(f->st.location[i]));
        char chip[FLAP_CHIP_TEXT] = "";
        if (f->cfg.numbered & (1u << i)) flap_format_chip(f->cfg.numbers[i], chip);
        add_opt_string(pet, "chip", chip);
        int access = flap_pet_access(f, i + 1);
        add_opt_string(pet, "access", access < 0 ? NULL : flap_access_name(access));
        int wanted = -1;
        flap_change_t step = flap_access_change(f, i + 1, &wanted);
        add_change(pet, "change", step, wanted < 0 ? NULL : flap_access_name(wanted),
                   "change_failed", flap_access_failure(f, i + 1));
        cJSON_AddItemToArray(pets, pet);
    }
    json_flush(js);
    // numbers read from the flap that no pet has yet
    cJSON *fresh = cJSON_AddArrayToObject(o, "new_chips");
    uint8_t numbers[FLAP_LONG_RECORDS * FLAP_SEEN_CHIPS][FLAP_CHIP_LEN];
    int count = flap_new_chips(f, numbers, FLAP_LONG_RECORDS * FLAP_SEEN_CHIPS);
    for (int i = 0; i < count; i++) {
        char chip[FLAP_CHIP_TEXT];
        flap_format_chip(numbers[i], chip);
        cJSON_AddItemToArray(fresh, cJSON_CreateString(chip));
    }
    send_passages(js, f);
}

static esp_err_t status_get(httpd_req_t *r)
{
    if (!authorized(r)) return ESP_OK;
    bridge_status_t *s = malloc(sizeof *s);
    json_stream_t *js = calloc(1, sizeof *js);
    if (js) js->o = cJSON_CreateObject();
    if (!s || !js || !js->o) {
        if (js) cJSON_Delete(js->o);
        free(js);
        free(s);
        return httpd_resp_send_500(r);
    }
    js->r = r;
    httpd_resp_set_type(r, "application/json; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    bridge_get_status(s);
    send_status(js, s);
    json_write(js, "}");
    json_push(js);
    // a cut answer must not look whole: ESP_FAIL closes the connection without the last chunk
    esp_err_t result = js->failed ? ESP_FAIL : httpd_resp_send_chunk(r, NULL, 0);
    cJSON_Delete(js->o);
    free(js);
    free(s);
    return result;
}

// ---- debug log of the status page ----

// How many bytes src starts a valid UTF-8 sequence with, 0 if it starts none.
static int utf8_len(const char *src)
{
    unsigned char c = (unsigned char)*src;
    int n = c < 0x80 ? 1 : (c & 0xe0) == 0xc0 ? 2 : (c & 0xf0) == 0xe0 ? 3 : (c & 0xf8) == 0xf0 ? 4 : 0;
    for (int i = 1; i < n; i++)
        if (((unsigned char)src[i] & 0xc0) != 0x80) return 0;
    return n;
}

// Copies src into dst (cap bytes, always terminated) with what JSON forbids escaped. A log line
// can hold raw bytes (a key learnt from the air), and one of those would leave the whole answer
// invalid UTF-8, which aborts the parse of the page and of any other reader: escaped one by one,
// while text that is valid UTF-8 goes through as it is.
static void json_escape(char *dst, size_t cap, const char *src)
{
    size_t o = 0;
    while (*src && o + 7 < cap) {
        unsigned char c = (unsigned char)*src;
        int n = utf8_len(src);
        if (c == '"' || c == '\\') { dst[o++] = '\\'; dst[o++] = (char)c; src++; }
        else if (c < 0x20 || c == 0x7f || !n) {
            o += (size_t)snprintf(dst + o, cap - o, "\\u%04x", c);
            src++;
        } else {
            for (int i = 0; i < n && o + 7 < cap; i++) dst[o++] = *src++;
        }
    }
    dst[o] = '\0';
}

// A number of this start of the hub: the page keeps the lines it has received, and tells them apart.
static uint32_t boot_number(void)
{
    static uint32_t boot;
    while (!boot) boot = esp_random();
    return boot;
}

// Open to everybody: tools/wlan_update.py follows an update by it, without a sign-in.
static esp_err_t version_get(httpd_req_t *r)
{
    char text[96];
    snprintf(text, sizeof text, "{\"firmware\":\"%s\",\"boot\":%u}", esp_app_get_description()->version, (unsigned)boot_number());
    httpd_resp_set_type(r, "application/json; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_sendstr(r, text);
}

// Streamed a line at a time (debug_log_snapshot), like the raw dump above: copying the whole
// ring took 8.6 KB of a heap that has none to spare on every poll of the page.
static esp_err_t log_get(httpd_req_t *r)
{
    if (!authorized(r)) return ESP_OK;
    debug_log_view_t view;
    debug_log_snapshot(&view);
    hub_radio_t radio;
    hub_get_radio(&radio);
    char routine[2 * sizeof g_cfg.log_routine], head[2 * sizeof g_cfg.log_routine + 320];
    json_escape(routine, sizeof routine, g_cfg.log_routine);
    int n = snprintf(head, sizeof head,
                     "{\"boot\":%u,\"first\":%u,\"routine\":\"%s\","
                     "\"radio\":{\"started\":%s,\"channel\":%u,\"frames\":%u,"
                     "\"dropped\":%u,\"last_rssi\":%d,\"tx_done\":%u,\"tx_failed\":%u,\"tx_acked\":%u,"
                     "\"last_tx_us\":%d},\"lines\":[",
                     (unsigned)boot_number(), (unsigned)view.first, routine, radio.started ? "true" : "false",
                     (unsigned)radio.channel, (unsigned)radio.frames, (unsigned)radio.dropped,
                     (int)radio.last_rssi, (unsigned)radio.tx_done, (unsigned)radio.tx_failed,
                     (unsigned)radio.tx_acked, (int)radio.last_tx_us);
    httpd_resp_set_type(r, "application/json; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_send_chunk(r, head, n);

    debug_line_t line;
    char text[2 * DEBUG_LOG_TEXT], entry[2 * DEBUG_LOG_TEXT + 64];
    for (int i = 0; debug_log_read(&view, i, &line); i++) {
        struct tm tm;
        localtime_r(&line.time, &tm);
        char at[9] = "";    // empty until SNTP has set the clock
        if (tm.tm_year + 1900 >= 2024) strftime(at, sizeof at, "%H:%M:%S", &tm);
        json_escape(text, sizeof text, line.text);
        n = snprintf(entry, sizeof entry, "%s{\"time\":%s%s%s,\"count\":%u,\"text\":\"%s\"}",
                     i ? "," : "", at[0] ? "\"" : "", at[0] ? at : "null", at[0] ? "\"" : "",
                     (unsigned)line.count, text);
        httpd_resp_send_chunk(r, entry, n);
    }
    httpd_resp_send_chunk(r, "]}", HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(r, NULL, 0);
}

// ---- raw dump of the status page: every frame heard while listening, unfiltered ----

#define DUMP_SLICE  4                       // frames held at once, see rawdump_get
#define DUMP_ENTRY  384                     // longest JSON of one, hex included

// Written straight out, a few frames at a time: a copy of the whole ring is 15 KB, and the JSON
// tree of it as much again, which this heap cannot spare -- it leaves lwIP without the buffers
// MQTT sends through, and every other allocation of the page failing with it. A frame arriving
// mid-read shifts the ring, so a dump read while one does may repeat or skip one frame.
static esp_err_t rawdump_get(httpd_req_t *r)
{
    if (!authorized(r)) return ESP_OK;
    httpd_resp_set_type(r, "application/json; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    char routine[2 * sizeof g_cfg.rawdump_routine], head[2 * sizeof g_cfg.rawdump_routine + 32];
    json_escape(routine, sizeof routine, g_cfg.rawdump_routine);
    int n = snprintf(head, sizeof head, "{\"routine\":\"%s\",\"frames\":[", routine);
    httpd_resp_send_chunk(r, head, n);

    rawdump_frame_t slice[DUMP_SLICE];
    char out[DUMP_SLICE * DUMP_ENTRY];
    char hex[2 * RAWDUMP_FRAME_MAX + 1];
    for (int from = 0, n; (n = hub_rawdump(slice, from, DUMP_SLICE)) > 0; from += n) {
        int off = 0;
        for (int i = 0; i < n; i++) {
            struct tm tm;
            time_t at = (time_t)slice[i].at;
            localtime_r(&at, &tm);
            char text[9] = "";    // empty until SNTP has set the clock
            if (tm.tm_year + 1900 >= 2024) strftime(text, sizeof text, "%H:%M:%S", &tm);
            rec_to_hex(slice[i].bytes, slice[i].len, hex);
            off += snprintf(out + off, sizeof out - (size_t)off,
                            "%s{\"time\":%s%s%s,\"role\":\"%c\",\"tag\":\"%s\",\"hex\":\"%s\",\"len\":%u}",
                            from + i ? "," : "", text[0] ? "\"" : "", text[0] ? text : "null",
                            text[0] ? "\"" : "", slice[i].role, slice[i].tag, hex, (unsigned)slice[i].len);
        }
        httpd_resp_send_chunk(r, out, off);
    }
    httpd_resp_send_chunk(r, "]}", HTTPD_RESP_USE_STRLEN);
    return httpd_resp_send_chunk(r, NULL, 0);
}

// Empties the dump.
static esp_err_t rawdump_clear_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    hub_rawdump_clear();
    httpd_resp_set_status(r, "204 No Content");
    return httpd_resp_send(r, NULL, 0);
}

// Empties the log; the page then empties the lines it kept.
static esp_err_t log_clear_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    debug_log_clear();
    httpd_resp_set_status(r, "204 No Content");
    return httpd_resp_send(r, NULL, 0);
}

static esp_err_t config_get(httpd_req_t *r);

static esp_err_t root_get(httpd_req_t *r)
{
    // no placeholder in it: streamed, instead of 14 KB held at once by send_page
    if (s_ap_mode) return config_get(r);
    if (!authorized(r)) return ESP_OK;
    return send_file(r, "text/html; charset=utf-8", "index.html");
}

// ---- configuration page ----

// Passwords are never sent back to the browser.
static const char *secret_hint(bool is_set)
{
    return is_set ? "unverändert" : "";
}

static esp_err_t config_get(httpd_req_t *r)
{
    if (!authorized(r)) return ESP_OK;
    const hub_cfg_t *c = &g_cfg;
    char port[8];
    snprintf(port, sizeof port, "%u", c->mqtt_port);
    const var_t vars[] = {
        { "W5S", c->wifi5_ssid },
        { "W5P_HINT", secret_hint(c->wifi5_pass[0]) },
        { "CC", c->country },
        { "MQH", c->mqtt_host },
        { "MQP", port },
        { "MQU", c->mqtt_user },
        { "MQW_HINT", secret_hint(c->mqtt_pass[0]) },
        { "MQPRE", c->mqtt_prefix },
        { "MQDIS", c->disc_prefix },
        { "TOGGLE_CHECKED", c->toggle_on_in ? "checked" : "" },
        { "CURFEW_CHECKED", c->curfew_shown ? "checked" : "" },
        { "HADE", c->ha_english ? "" : "selected" },
        { "HAEN", c->ha_english ? "selected" : "" },
        { "BATT0", c->battery_type == HUB_BATT_ALKALINE ? "selected" : "" },
        { "BATT1", c->battery_type == HUB_BATT_NIMH4 ? "selected" : "" },
        { "BATT2", c->battery_type == HUB_BATT_NIMH5 ? "selected" : "" },
        { "TZ", c->tz },
        { "NTP", c->ntp },
        { "OTA_HINT", secret_hint(c->ota_pass[0]) },
        { "BACK_HIDDEN", s_ap_mode ? "hidden" : "" },
        { "SETUP", s_ap_mode ? "data-setup" : "" },
        { "VERSION", esp_app_get_description()->version },
    };
    return send_page(r, "config.html", vars, sizeof vars / sizeof vars[0]);
}

static void url_decode(const char *src, size_t len, char *dst, size_t max_len)
{
    size_t i = 0, j = 0;
    while (j < len && i + 1 < max_len) {
        if (src[j] == '+') {
            dst[i++] = ' ';
            j++;
        } else if (src[j] == '%' && j + 2 < len && isxdigit((unsigned char)src[j + 1]) &&
                   isxdigit((unsigned char)src[j + 2])) {
            char hex[3] = { src[j + 1], src[j + 2], 0 };
            dst[i++] = (char)strtol(hex, NULL, 16);
            j += 3;
        } else {
            dst[i++] = src[j++];
        }
    }
    dst[i] = '\0';
}

// Returns false if the field is absent. Too long values are reported through *too_long.
static bool form_get(const char *body, const char *key, char *dst, size_t max_len, bool *too_long)
{
    size_t klen = strlen(key);
    const char *p = body;
    while (p && *p) {
        if (!strncmp(p, key, klen) && p[klen] == '=') {
            const char *v = p + klen + 1;
            char tmp[300];
            url_decode(v, strcspn(v, "&"), tmp, sizeof tmp);
            if (strlcpy(dst, tmp, max_len) >= max_len) *too_long = true;
            return true;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    return false;
}

static bool topic_prefix_ok(const char *s)
{
    return !strpbrk(s, "+#") && s[0] != '/' && (!s[0] || s[strlen(s) - 1] != '/');
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// 16 hex digits, optionally separated, in the order of the bytes on air.
static bool parse_eui64(const char *s, uint8_t out[8])
{
    uint8_t value[8] = { 0 };
    int digits = 0;
    for (; *s; s++) {
        if (*s == ':' || *s == '-' || *s == ' ') continue;
        int d = hexval(*s);
        if (d < 0 || digits == 16) return false;
        value[digits / 2] = (uint8_t)(value[digits / 2] << 4 | d);
        digits++;
    }
    if (digits != 16) return false;
    memcpy(out, value, sizeof value);
    return true;
}

static void trim_spaces(char *s)
{
    size_t start = strspn(s, " "), n = strlen(s);
    while (n > start && s[n - 1] == ' ') n--;
    memmove(s, s + start, n - start);
    s[n - start] = '\0';
}

// Builds the new configuration in n. Returns NULL, or the reason why it is refused.
static const char *parse_config(const char *body, hub_cfg_t *n)
{
    bool too_long = false;
#define GET(key, field) form_get(body, key, n->field, sizeof n->field, &too_long)
    // blank password field = keep the stored one
#define GET_SECRET(key, field) do { char v[sizeof n->field] = ""; \
        if (form_get(body, key, v, sizeof v, &too_long) && v[0]) strlcpy(n->field, v, sizeof n->field); } while (0)

    GET("w5s", wifi5_ssid);
    if (strcmp(n->wifi5_ssid, g_cfg.wifi5_ssid)) n->wifi5_pass[0] = '\0';
    GET_SECRET("w5p", wifi5_pass);

    GET("cc", country);
    GET("mqh", mqtt_host);
    // the stored password is not sent to another server than the one it was entered for
    trim_spaces(n->mqtt_host);
    bool other_server = strcmp(n->mqtt_host, g_cfg.mqtt_host) != 0;
    if (other_server) n->mqtt_pass[0] = '\0';
    char port[8] = "";
    form_get(body, "mqp", port, sizeof port, &too_long);
    GET("mqu", mqtt_user);
    GET_SECRET("mqw", mqtt_pass);
    if (!n->mqtt_user[0]) n->mqtt_pass[0] = '\0';
    GET("mqpre", mqtt_prefix);
    GET("mqdis", disc_prefix);
    char toggle[4];
    n->toggle_on_in = form_get(body, "toggle", toggle, sizeof toggle, &too_long);
    n->curfew_shown = form_get(body, "cfshow", toggle, sizeof toggle, &too_long);
    char language[4] = "";
    if (form_get(body, "halang", language, sizeof language, &too_long)) n->ha_english = !strcmp(language, "en");
    char batt[4] = "";
    if (form_get(body, "batt", batt, sizeof batt, &too_long)) {
        long b = strtol(batt, NULL, 10);
        n->battery_type = b >= 0 && b < HUB_BATT_TYPES ? (uint8_t)b : HUB_BATT_ALKALINE;
    }
    GET("tz", tz);
    GET("ntp", ntp);
    GET_SECRET("ota", ota_pass);
#undef GET
#undef GET_SECRET
    if (too_long) return "Ein Wert ist zu lang.";
    long p = strtol(port, NULL, 10);
    if (p < 1 || p > 65535) return "Der MQTT-Port muss zwischen 1 und 65535 liegen.";
    n->mqtt_port = (uint16_t)p;
    cfg_sanitize(n);
    if (!n->wifi5_ssid[0]) return "Die SSID des WLANs fehlt.";
    if (!n->mqtt_host[0]) return "Der MQTT-Server fehlt.";
    if (other_server && g_cfg.mqtt_pass[0] && n->mqtt_user[0] && !n->mqtt_pass[0])
        return "Für den neuen MQTT-Server das MQTT-Passwort neu eingeben.";
    if (!topic_prefix_ok(n->mqtt_prefix) || !topic_prefix_ok(n->disc_prefix))
        return "Ein Topic-Präfix darf weder + noch # enthalten und nicht mit / beginnen oder enden.";
    if (strlen(n->ota_pass) < 8 && (s_ap_mode || n->ota_pass[0]))
        return "Das OTA-Passwort braucht mindestens 8 Zeichen.";
    return NULL;
}

static esp_err_t config_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    if (r->content_len == 0 || r->content_len > FORM_MAX)
        return message(r, "400 Bad Request", "Ungültige Einstellungen", "Unerwartete Grösse des Formulars.", 0);
    char *body = malloc(r->content_len + 1);
    hub_cfg_t *n = malloc(sizeof *n);
    if (!body || !n) {
        free(body);
        free(n);
        return httpd_resp_send_500(r);
    }
    size_t got = 0;
    int timeouts = 0;
    while (got < r->content_len) {
        int k = httpd_req_recv(r, body + got, r->content_len - got);
        if (k == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) continue;
        if (k <= 0) {
            free(body);
            free(n);
            return ESP_FAIL;
        }
        got += (size_t)k;
    }
    body[got] = '\0';
    *n = g_cfg;
    const char *error = parse_config(body, n);
    free(body);
    if (error) {
        free(n);
        return message(r, "400 Bad Request", "Ungültige Einstellungen", error, 0);
    }
    g_cfg = *n;
    free(n);
    cfg_save();
    message(r, "200 OK", "Gespeichert", "Der Hub startet mit den neuen Einstellungen.", 12);
    restart_soon();
    return ESP_OK;
}

// ---- restart (station mode only) ----

static esp_err_t restart_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    message(r, "200 OK", "Neustart", "Der Hub startet neu.", 12);
    restart_soon();
    return ESP_OK;
}

// ---- calibration of the passages (station mode only) ----

// Reads a short form into body. False if its size is unexpected or it cannot be read.
static bool read_form(httpd_req_t *r, char *body, size_t size)
{
    if (r->content_len == 0 || r->content_len >= size) return false;
    size_t got = 0;
    while (got < r->content_len) {
        int k = httpd_req_recv(r, body + got, r->content_len - got);
        if (k <= 0) return false;
        got += (size_t)k;
    }
    body[got] = '\0';
    return true;
}

static esp_err_t back_to_status(httpd_req_t *r)
{
    return go_to(r, "/");
}

// ---- sign-in ----

static esp_err_t login_page(httpd_req_t *r, bool wrong)
{
    const var_t vars[] = { { "WRONG_HIDDEN", wrong ? "" : "hidden" } };
    if (wrong) httpd_resp_set_status(r, "401 Unauthorized");
    return send_page(r, "login.html", vars, 1);
}

static esp_err_t login_get(httpd_req_t *r)
{
    return signed_in(r) ? back_to_status(r) : login_page(r, false);
}

// Form fields: pass, and stay to remain signed in after the browser was closed.
static esp_err_t login_post(httpd_req_t *r)
{
    if (!same_origin(r)) return ESP_OK;
    char body[512], stay[4], given[sizeof g_cfg.ota_pass] = "", expected[sizeof g_cfg.ota_pass] = "";
    bool too_long = false;
    if (!read_form(r, body, sizeof body)) return login_page(r, true);
    form_get(body, "pass", given, sizeof given, &too_long);
    bool remember = form_get(body, "stay", stay, sizeof stay, &too_long);
    strlcpy(expected, g_cfg.ota_pass, sizeof expected);
    // over the whole buffers: takes as long whatever is wrong
    size_t end = strlen(given);
    memset(given + end, 0, sizeof given - end);
    if (too_long || mbedtls_ct_memcmp(given, expected, sizeof given)) {
        ESP_LOGW(TAG, "sign-in with a wrong password");
        vTaskDelay(pdMS_TO_TICKS(WRONG_PASSWORD_MS));
        return login_page(r, true);
    }
    int64_t expiry = (int64_t)time(NULL) + (remember ? SESSION_LONG_S : SESSION_SHORT_S);
    uint8_t mac[SESSION_MAC_LEN];
    char token[SESSION_TOKEN], cookie[SESSION_TOKEN + 80];
    if (!session_mac(expiry, mac)) return httpd_resp_send_500(r);
    session_format(token, expiry, mac);
    if (!session_cookie(cookie, sizeof cookie, token, remember)) return httpd_resp_send_500(r);
    httpd_resp_set_hdr(r, "Set-Cookie", cookie);
    return back_to_status(r);
}

static esp_err_t logout_post(httpd_req_t *r)
{
    if (!same_origin(r)) return ESP_OK;
    char cookie[80];
    session_cookie(cookie, sizeof cookie, "", false);
    httpd_resp_set_hdr(r, "Set-Cookie", cookie);
    return go_to(r, "/login");
}

// Form fields: name, with slot to rename that pet (an empty name forgets it), or with chip
// (a number read from the flap) to add its pet.
static esp_err_t pet_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    char body[192], slot_text[4] = "", chip[24] = "", name[FLAP_NAME_LEN] = "";
    bool too_long = false;
    if (!read_form(r, body, sizeof body)) return message(r, "400 Bad Request", "Ungültige Anfrage", "Unerwartetes Formular.", 0);
    bool rename = form_get(body, "slot", slot_text, sizeof slot_text, &too_long);
    form_get(body, "chip", chip, sizeof chip, &too_long);
    bool named = form_get(body, "name", name, sizeof name, &too_long);
    trim_spaces(name);
    long slot = strtol(slot_text, NULL, 10);
    uint8_t number[FLAP_CHIP_LEN];
    bool ok = named && !too_long && !strchr(name, ',') &&
              (rename ? slot >= 1 && slot <= FLAP_MAX_PETS : name[0] && flap_parse_chip(chip, number));
    if (!ok)
        return message(r, "400 Bad Request", "Ungültige Katze", "Nötig ist ein Name ohne Komma mit höchstens 31 Bytes.", 0);
    if (rename) bridge_rename_pet((int)slot, name);
    else bridge_add_pet(number, name);
    return back_to_status(r);
}

// Form fields: id with action = "out", "in", "not-out" (read inside, it did not go out) or
// "not-in" (read outside, it did not come in).
static esp_err_t passage_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    char body[128];
    if (!read_form(r, body, sizeof body)) return message(r, "400 Bad Request", "Ungültige Anfrage", "Unerwartetes Formular.", 0);
    char id_text[12] = "", action[8] = "";
    bool too_long = false;
    form_get(body, "id", id_text, sizeof id_text, &too_long);
    form_get(body, "action", action, sizeof action, &too_long);
    uint32_t id = strtoul(id_text, NULL, 10);
    static const struct { const char *action; flap_dir_t dir; } told[] = {
        { "out", FLAP_DIR_OUT }, { "in", FLAP_DIR_IN },
        { "not-out", FLAP_DIR_STAYED_IN }, { "not-in", FLAP_DIR_STAYED_OUT },
    };
    int dir = -1;
    for (size_t i = 0; i < sizeof told / sizeof told[0]; i++) {
        if (!strcmp(action, told[i].action)) dir = told[i].dir;
    }
    if (too_long || !id || dir < 0)
        return message(r, "400 Bad Request", "Ungültige Anfrage", "Eine Richtung wählen.", 0);
    bridge_label_passage(id, (flap_dir_t)dir);
    return back_to_status(r);
}

// ---- pet positions (station mode only) ----

// Form field: inside or outside, the button pressed; its value is the pet slot.
static esp_err_t location_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    char body[32], slot_text[4] = "";
    bool too_long = false;
    if (!read_form(r, body, sizeof body)) return message(r, "400 Bad Request", "Ungültige Anfrage", "Unerwartetes Formular.", 0);
    int location = FLAP_LOC_INSIDE;
    if (!form_get(body, "inside", slot_text, sizeof slot_text, &too_long)) {
        location = FLAP_LOC_OUTSIDE;
        form_get(body, "outside", slot_text, sizeof slot_text, &too_long);
    }
    long slot = strtol(slot_text, NULL, 10);
    if (too_long || slot < 1 || slot > FLAP_MAX_PETS)
        return message(r, "400 Bad Request", "Ungültige Anfrage", "Eine Katze und einen Aufenthaltsort wählen.", 0);
    bridge_set_pet_location((int)slot, location);
    return back_to_status(r);
}

// ---- commands to the flap (station mode only) ----

// Form fields: lock = a lock mode; chips = "read"; curfew_memory = "read" to read the curfew a
// flap using records keeps itself, "resolve" to also extend the deep key from it and rsN/reN
// (HH:MM) and roN ("on" or absent) of window N, 0..3, the times and on/off state known some
// other way to be the real ones, or "write" to send wsN/weN/woN (same shape) into the flap's own
// curfew memory (flap_write_curfew_memory); time = "set"; remove = a slot, to remove the chip of
// its pet from the flap; pet = a slot, with access = an access name chosen in its list; or the
// replay = hex, a capture's bytes sent to the flap untouched (debug); or the
// curfew form: its times lock_at and unlock_at, with curfew = "on" or "off" when that button was
// pressed. The other curfew windows of the form, w1l, w1u, w2l, w2u, w3l and w3u (both empty =
// not used), as the text of flap_set_curfew_extra. False if the form has none, or they are not
// times.
static bool windows_of_form(const char *body, char *spec, size_t size, bool *too_long, bool *valid)
{
    char first[8];
    spec[0] = '\0';
    *valid = true;
    if (!form_get(body, "w1l", first, sizeof first, too_long)) return false;
    for (int i = 1; i <= FLAP_CURFEW_EXTRA; i++) {
        char key[4] = { 'w', (char)('0' + i), 'l', 0 }, lo[8] = "", hi[8] = "";
        form_get(body, key, lo, sizeof lo, too_long);
        key[2] = 'u';
        form_get(body, key, hi, sizeof hi, too_long);
        if (i > 1) strlcat(spec, ",", size);
        if (lo[0] || hi[0]) {
            strlcat(spec, lo, size);
            strlcat(spec, "-", size);
            strlcat(spec, hi, size);
        }
    }
    flap_cfg_t probe;
    *valid = !*too_long && flap_parse_curfew_extra(spec, &probe);
    return true;
}

// The four curfew entries of a form, named <sp>0.."s"/"e"/"o"i (times HH:MM, on "on" or
// absent): used for both "resolve" (rsN/reN/roN) and "write" (wsN/weN/woN). To write, a window
// left empty and off is an unused one, as the official hub sends it: 12:00-12:05, off. To
// resolve, every time counts, as the key is worked out from them. False if a time is not HH:MM.
static bool curfew_entries_of_form(const char *body, char sp, rec_curfew_entry_t entries[4], bool *too_long)
{
    for (int i = 0; i < 4; i++) {
        char name[4] = { sp, 0, (char)('0' + i), 0 }, s[8] = "", e[8] = "", on[4] = "";
        uint16_t smin, emin;
        name[1] = 's';
        form_get(body, name, s, sizeof s, too_long);
        name[1] = 'e';
        form_get(body, name, e, sizeof e, too_long);
        name[1] = 'o';
        form_get(body, name, on, sizeof on, too_long);
        if (sp == 'w' && !s[0] && !e[0] && !on[0]) {
            smin = 12 * 60;
            emin = 12 * 60 + 5;
        } else if (!flap_parse_hhmm(s, &smin) || !flap_parse_hhmm(e, &emin)) {
            return false;
        }
        entries[i] = (rec_curfew_entry_t){ .start_hour = (uint8_t)(smin / 60), .start_min = (uint8_t)(smin % 60),
            .end_hour = (uint8_t)(emin / 60), .end_min = (uint8_t)(emin % 60), .on = on[0] != 0 };
    }
    return true;
}

// Decodes hex (even length) into out (up to cap bytes); false if malformed or too long.
static bool decode_hex(const char *hex, uint8_t *out, size_t cap, size_t *n)
{
    size_t len = strlen(hex);
    if (len == 0 || len % 2 || len / 2 > cap) return false;
    for (size_t i = 0; i < len; i += 2) {
        int hi = hexval(hex[i]), lo = hexval(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i / 2] = (uint8_t)((hi << 4) | lo);
    }
    *n = len / 2;
    return true;
}

static esp_err_t command_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    char body[160], value[16] = "", unlock_at[8] = "", hex[128] = "";
    bool too_long = false, ok = false;
    if (!read_form(r, body, sizeof body)) return message(r, "400 Bad Request", "Ungültige Anfrage", "Unerwartetes Formular.", 0);
    if (form_get(body, "lock", value, sizeof value, &too_long)) {
        int mode = flap_lock_from_name(value);
        if ((ok = mode >= 0)) bridge_set_lock(mode);
    } else if (form_get(body, "chips", value, sizeof value, &too_long)) {
        if ((ok = !strcmp(value, "read"))) bridge_read_chips();
    } else if (form_get(body, "key", value, sizeof value, &too_long)) {
        if ((ok = !strcmp(value, "search"))) bridge_forget_key();
    } else if (form_get(body, "assign_key", value, sizeof value, &too_long)) {
        if ((ok = !strcmp(value, "new"))) bridge_assign_key();
    } else if (form_get(body, "curfew_memory", value, sizeof value, &too_long)) {
        if (!strcmp(value, "read")) { ok = true; bridge_request_state(REC_CURFEW); }
        else if (!strcmp(value, "resolve") || !strcmp(value, "write") || !strcmp(value, "chain")) {
            rec_curfew_entry_t entries[4];
            bool valid = curfew_entries_of_form(body, value[0] == 'r' ? 'r' : 'w', entries, &too_long);
            if (!valid || too_long) {
                return message(r, "400 Bad Request", "Ungültige Anfrage", "Die Zeiten der Ausgangssperre müssen die Form HH:MM haben.", 0);
            }
            ok = true;
            if (value[0] == 'r') bridge_resolve_curfew_key(entries);
            else if (value[0] == 'c') bridge_write_curfew_chain(entries);
            else bridge_write_curfew_memory(entries);
        }
    } else if (form_get(body, "time", value, sizeof value, &too_long)) {
        char offset_text[8] = "";
        form_get(body, "offset", offset_text, sizeof offset_text, &too_long);
        long offset = strtol(offset_text, NULL, 10);
        if ((ok = !too_long && !strcmp(value, "set") && offset >= -720 && offset <= 720)) bridge_set_time((int)offset);
    } else if (form_get(body, "state", value, sizeof value, &too_long)) {
        // a test, with no button: the type to ask the flap for, two hexadecimal digits
        char *end;
        long type = strtol(value, &end, 16);
        if ((ok = !too_long && *end == 0 && value[0] && type > 0 && type <= 0xff)) bridge_request_state((int)type);
    } else if (form_get(body, "replay", hex, sizeof hex, &too_long)) {
        // a test, with no button: a capture's hex, sent to the flap verbatim, untouched by record.h
        uint8_t frame[64];
        size_t n = 0;
        if ((ok = !too_long && decode_hex(hex, frame, sizeof frame, &n))) bridge_replay_frame(frame, n);
    } else if (form_get(body, "remove", value, sizeof value, &too_long)) {
        long slot = strtol(value, NULL, 10);
        if ((ok = !too_long && slot >= 1 && slot <= FLAP_MAX_PETS)) bridge_remove_chip((int)slot);
    } else if (form_get(body, "lock_at", value, sizeof value, &too_long)) {
        uint16_t lo, hi;
        form_get(body, "unlock_at", unlock_at, sizeof unlock_at, &too_long);
        // no first window: both empty, for a flap using records (the hub refuses it for another)
        if (!value[0] && !unlock_at[0]) lo = hi = 0;
        else if (!flap_parse_hhmm(value, &lo) || !flap_parse_hhmm(unlock_at, &hi))
            return message(r, "400 Bad Request", "Ungültige Anfrage", "Die Zeiten der Ausgangssperre müssen die Form HH:MM haben.", 0);
        // the other windows come with the times, from the same table
        char spec[40];
        bool windows_valid;
        bool windows = windows_of_form(body, spec, sizeof spec, &too_long, &windows_valid);
        if (!windows_valid)
            return message(r, "400 Bad Request", "Ungültige Anfrage", "Die Fenster der Ausgangssperre müssen die Form HH:MM bis HH:MM haben.", 0);
        bool pressed = form_get(body, "curfew", value, sizeof value, &too_long);
        bool on = pressed && !strcmp(value, "on");
        if ((ok = !pressed || on || !strcmp(value, "off"))) {
            // saving the times, or turning the curfew on, also writes them into the flap
            if (windows) bridge_set_curfew_extra(spec);
            bridge_set_curfew_times(lo, hi, !pressed || on);
            if (pressed) bridge_set_curfew(on);
        }
    } else if (form_get(body, "curfew", value, sizeof value, &too_long)) {
        // the button alone, the table of times being hidden: the times kept are used
        bool on = !strcmp(value, "on");
        if ((ok = on || !strcmp(value, "off"))) bridge_set_curfew(on);
    } else {
        char choice[12] = "";
        if (form_get(body, "pet", value, sizeof value, &too_long) &&
            form_get(body, "access", choice, sizeof choice, &too_long)) {
            long slot = strtol(value, NULL, 10);
            int access = flap_access_from_name(choice);
            ok = !too_long && access >= 0 && slot >= 1 && slot <= FLAP_MAX_PETS;
            if (ok) bridge_set_pet_access((int)slot, access);
        }
    }
    if (!ok || too_long) return message(r, "400 Bad Request", "Ungültige Anfrage", "Unbekannter Befehl.", 0);
    return back_to_status(r);
}

// ---- listening mode (station mode only) ----

// Form fields: action = "on" or "off" (listening); filter = an address, or "all" to show every hub in
// the log; use = an address to take as that of this hub, or "default" for the one of the chip.
// Sets the tags the log of the page never keeps; the serial console keeps every line either way.
static esp_err_t log_filter_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    char body[768], value[sizeof g_cfg.log_routine] = "";
    bool too_long = false;
    if (!read_form(r, body, sizeof body))
        return message(r, "400 Bad Request", "Ungültige Anfrage", "Unerwartetes Formular.", 0);
    if (!form_get(body, "routine", value, sizeof value, &too_long) || too_long)
        return message(r, "400 Bad Request", "Ungültige Anfrage", "Die Liste der Tags ist zu lang.", 0);
    strlcpy(g_cfg.log_routine, value, sizeof g_cfg.log_routine);
    cfg_sanitize(&g_cfg);
    cfg_save();
    httpd_resp_set_status(r, "204 No Content");
    return httpd_resp_send(r, NULL, 0);
}

// Sets the tags the dump never keeps, as tag_is_routine reads them. An empty list puts the
// default one back, so what is kept stays the same across a restart (cfg_sanitize).
static esp_err_t rawdump_filter_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    char body[768], value[sizeof g_cfg.rawdump_routine] = "";
    bool too_long = false;
    if (!read_form(r, body, sizeof body))
        return message(r, "400 Bad Request", "Ungültige Anfrage", "Unerwartetes Formular.", 0);
    if (!form_get(body, "routine", value, sizeof value, &too_long) || too_long)
        return message(r, "400 Bad Request", "Ungültige Anfrage", "Die Liste der Tags ist zu lang.", 0);
    strlcpy(g_cfg.rawdump_routine, value, sizeof g_cfg.rawdump_routine);
    cfg_sanitize(&g_cfg);
    cfg_save();
    httpd_resp_set_status(r, "204 No Content");
    return httpd_resp_send(r, NULL, 0);
}

static esp_err_t listen_post(httpd_req_t *r)
{
    if (!authorized(r) || !same_origin(r)) return ESP_OK;
    char body[96], action[8] = "", value[24] = "";
    bool too_long = false;
    if (!read_form(r, body, sizeof body)) return message(r, "400 Bad Request", "Ungültige Anfrage", "Unerwartetes Formular.", 0);
    uint8_t a[8];
    if (form_get(body, "filter", value, sizeof value, &too_long)) {
        if (!strcmp(value, "all")) hub_set_listen_filter(NULL);
        else if (!too_long && parse_eui64(value, a)) hub_set_listen_filter(a);
        else return message(r, "400 Bad Request", "Ungültige Anfrage", "Einen Hub der Liste wählen.", 0);
    } else if (form_get(body, "use", value, sizeof value, &too_long)) {
        if (!strcmp(value, "default")) hub_default_address(a);
        else if (too_long || !parse_eui64(value, a)) return message(r, "400 Bad Request", "Ungültige Anfrage", "Die Adresse muss aus 16 Hexziffern bestehen.", 0);
        hub_set_address(a);
    } else {
        form_get(body, "action", action, sizeof action, &too_long);
        if (strcmp(action, "on") && strcmp(action, "off"))
            return message(r, "400 Bad Request", "Ungültige Anfrage", "Ein oder aus wählen.", 0);
        hub_set_listening(!strcmp(action, "on"));
    }
    return back_to_status(r);
}

// ---- captive portal (access point mode only) ----

// Phones check for Internet access by fetching known URLs, which the captive DNS leads here:
// redirecting them makes the phone open the configuration page.
static esp_err_t portal_redirect(httpd_req_t *r, httpd_err_code_t error)
{
    httpd_resp_set_status(r, "302 Found");
    httpd_resp_set_hdr(r, "Location", AP_URL);
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_sendstr(r, "Redirecting to the setup page");    // iOS ignores an empty response
}

static void start_server(void)
{
    load_secret();
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.lru_purge_enable = true;
    // Silently dropped past this number, the last registered first: keep room above what
    // start_server registers (10 common + 15 of a station), or a route answers 404.
    cfg.max_uri_handlers = 28;
    // leave sockets (CONFIG_LWIP_MAX_SOCKETS) for the captive DNS and OTA
    if (s_ap_mode) cfg.max_open_sockets = 4;
    httpd_handle_t server = NULL;
    if (httpd_start(&server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "cannot start the HTTP server");
        return;
    }
    const httpd_uri_t common[] = {
        { .uri = "/",       .method = HTTP_GET,  .handler = root_get },
        { .uri = "/config", .method = HTTP_GET,  .handler = config_get },
        { .uri = "/config", .method = HTTP_POST, .handler = config_post },
        { .uri = "/style.css", .method = HTTP_GET, .handler = style_get },
        { .uri = "/app.js", .method = HTTP_GET, .handler = script_get },
        { .uri = "/lang.js", .method = HTTP_GET, .handler = lang_get },
        { .uri = "/menu.js", .method = HTTP_GET, .handler = menu_get },
        { .uri = "/login",  .method = HTTP_GET,  .handler = login_get },
        { .uri = "/login",  .method = HTTP_POST, .handler = login_post },
        { .uri = "/logout", .method = HTTP_POST, .handler = logout_post },
    };
    const httpd_uri_t station[] = {
        { .uri = "/api/status", .method = HTTP_GET,  .handler = status_get },
        { .uri = "/api/log",    .method = HTTP_GET,  .handler = log_get },
        { .uri = "/api/rawdump", .method = HTTP_GET, .handler = rawdump_get },
        { .uri = "/api/version", .method = HTTP_GET, .handler = version_get },
        { .uri = "/restart",    .method = HTTP_POST, .handler = restart_post },
        { .uri = "/passage",    .method = HTTP_POST, .handler = passage_post },
        { .uri = "/pets",       .method = HTTP_POST, .handler = pet_post },
        { .uri = "/location",   .method = HTTP_POST, .handler = location_post },
        { .uri = "/listen",     .method = HTTP_POST, .handler = listen_post },
        { .uri = "/log/clear",  .method = HTTP_POST, .handler = log_clear_post },
        { .uri = "/log/filter", .method = HTTP_POST, .handler = log_filter_post },
        { .uri = "/rawdump/clear", .method = HTTP_POST, .handler = rawdump_clear_post },
        { .uri = "/rawdump/filter", .method = HTTP_POST, .handler = rawdump_filter_post },
        { .uri = "/command",    .method = HTTP_POST, .handler = command_post },
        { .uri = "/update",     .method = HTTP_POST, .handler = update_post },
    };
    for (size_t i = 0; i < sizeof common / sizeof common[0]; i++) httpd_register_uri_handler(server, &common[i]);
    if (s_ap_mode) {
        httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, portal_redirect);
    } else {
        for (size_t i = 0; i < sizeof station / sizeof station[0]; i++) httpd_register_uri_handler(server, &station[i]);
    }
}

void web_start(void)
{
    start_server();
}

void web_setup_portal(int timeout_sec)
{
    ESP_LOGW(TAG, "Starting SoftAP '" HUB_AP_SSID "' on " AP_URL " (timeout=%ds)", timeout_sec);
    s_ap_mode = true;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *netif = esp_netif_create_default_wifi_ap();
    wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wcfg));
    wifi_config_t ap = { 0 };
    strcpy((char *)ap.ap.ssid, HUB_AP_SSID);
    ap.ap.ssid_len = strlen(HUB_AP_SSID);
    ap.ap.channel = 6;
    ap.ap.max_connection = 4;
    ap.ap.authmode = WIFI_AUTH_OPEN;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    start_server();
    // the DHCP server already announces the hub as the DNS server (CONFIG_LWIP_DHCPS_ADD_DNS)
    esp_netif_ip_info_t ip;
    ESP_ERROR_CHECK(esp_netif_get_ip_info(netif, &ip));
    captive_dns_start(ip.ip.addr);
    ota_start();

    int64_t deadline = timeout_sec > 0 ? esp_timer_get_time() + (int64_t)timeout_sec * 1000000LL : 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (deadline > 0 && esp_timer_get_time() >= deadline) {
            ESP_LOGW(TAG, "Setup portal fallback timeout reached — rebooting to retry Wi-Fi");
            esp_restart();
        }
    }
}

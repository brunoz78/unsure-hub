idf_component_register(
    SRCS "main.c" "hub_config.c" "flap.c" "bridge.c" "web_ui.c" "ota.c" "captive_dns.c" "debug_log.c" "status_led.c"
         "listen.c" "record.c" "surenet_key.c" "capture.c" "rawdump.c" "ha_text.c" "rssi.c" "redact.c" "session.c"
    INCLUDE_DIRS "."
    # web pages; read from their own SPIFFS partition at request time (web_ui.c), not embedded
    REQUIRES nvs_flash esp_wifi esp_netif esp_event ieee802154 lwip app_update esp_coex esp_timer esp_hw_support
             mqtt json esp_http_server mbedtls mdns led_strip spiffs
)
# when the firmware was built, for the status page; in UTC, the page shows it in the zone of the browser
string(TIMESTAMP HUB_BUILT "%Y-%m-%dT%H:%M:%SZ" UTC)
set_source_files_properties(web_ui.c PROPERTIES COMPILE_DEFINITIONS "HUB_BUILT=\"${HUB_BUILT}\"")

idf_component_register(
    SRCS "main.c" "proto.c" "wifi_scanner.c" "zb_sniffer.c" "wifi_attacker.c"
         "pmkid_capture.c" "hs_capture.c" "probe_sniffer.c" "deauth_detect.c"
         "clients_hunt.c" "spectrum.c" "led_fx.c"
         "beacon_tx.c" "beacon_spam.c" "ciw.c" "softap.c" "apclone.c" "karma.c"
         "node_host_eth.c" "web_ui.c" "web_ui_core.c"
    INCLUDE_DIRS "."
    REQUIRES esp_wifi esp_netif nvs_flash esp_event ieee802154 esp_timer esp_driver_rmt
             esp_eth esp_driver_spi esp_http_server esp_app_format
)

# Embed the (gzipped) web-UI page. Like node_host_eth.c / web_ui.c, this is
# always compiled and embedded; --gc-sections drops the blob from the stock
# image because nothing references _binary_index_html_gz_* while C5_WEB_UI is 0.
# The page source stays reviewable as main/web/index.html; it is gzipped at
# configure time (CI's build image has gzip) so only the compressed copy ships.
find_program(GZIP_EXE gzip REQUIRED)
set(WEB_SRC "${CMAKE_CURRENT_SOURCE_DIR}/web/index.html")
set(WEB_GZ  "${CMAKE_CURRENT_BINARY_DIR}/index.html.gz")
execute_process(
    COMMAND "${GZIP_EXE}" -9 -c "${WEB_SRC}"
    OUTPUT_FILE "${WEB_GZ}"
    RESULT_VARIABLE _gz_rc)
if(NOT _gz_rc EQUAL 0)
    message(FATAL_ERROR "gzip of web/index.html failed (rc=${_gz_rc})")
endif()
target_add_binary_data(${COMPONENT_LIB} "${WEB_GZ}" BINARY)

# NODE-HOST bench toggle. Scoped to the main component (all readers —
# main.c, node_host_eth.h, web_ui.c/.h — live here) and set at component-
# registration time, so unlike a top-level add_compile_definitions() after
# project() it actually reaches the compile. C5_BENCH=1 turns on the wired
# Ethernet autostart and the web UI together; unset, the stock image is
# byte-identical.
if(DEFINED ENV{C5_BENCH} AND "$ENV{C5_BENCH}" STREQUAL "1")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE
        NODE_HOST_ETH_AUTOSTART=1 C5_WEB_UI=1 C5_ETH_STATIC_FALLBACK=1)
    message(STATUS "C5 BENCH build: NODE-HOST Ethernet autostart + web UI + static-IP fallback ON")
endif()

# Sanity-check bypass is a direct binary patch to ESP-IDF's libnet80211.a,
# applied to the toolchain install itself (not to anything built here) via
# tools/patch_libnet80211.sh — see c5_node/README.md's Building section,
# which this must run before. The wifi_sanity_override.c source file and
# its --wrap / --allow-multiple-definition flags are gone — neither
# approach worked because esp_wifi_80211_tx and its call to the sanity
# check live in the same object file, so the linker already treated the
# symbol as resolved internally.

# Sanity-check bypass is a direct binary patch to ESP-IDF's libnet80211.a,
# applied to the toolchain install itself (not to anything built here) via
# tools/patch_libnet80211.sh — see c5_node/README.md's Building section,
# which this must run before. The wifi_sanity_override.c source file and
# its --wrap / --allow-multiple-definition flags are gone — neither
# approach worked because esp_wifi_80211_tx and its call to the sanity
# check live in the same object file, so the linker already treated the
# symbol as resolved internally.

# WiFi-only build: stream audio to the Parakeet server without BLE HID.
# Select with -DDICTATION_WIFI_ONLY=ON (see the Makefile's build-wifi-only
# target). The normal build leaves this OFF.
option(DICTATION_WIFI_ONLY
  "Build without BLE HID (WiFi/WebSocket transcription only)" OFF)

# Build-time firmware version: "git describe --tags --always --dirty"
# (e.g. "v1.2.0-3-g14683f7" or "14683f7-dirty"), compiled in as
# FIRMWARE_VERSION. Fallback "unknown" when git is unavailable. The string
# is sanitized because it becomes a C string literal.
set(FIRMWARE_VERSION "unknown")
find_package(Git QUIET)
if(Git_FOUND)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" describe --tags --always --dirty
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE FIRMWARE_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE _git_describe_result
    ERROR_QUIET
  )
  if(NOT _git_describe_result EQUAL 0 OR NOT FIRMWARE_VERSION)
    set(FIRMWARE_VERSION "unknown")
  endif()
endif()
string(REPLACE "\\" "-" FIRMWARE_VERSION "${FIRMWARE_VERSION}")
string(REPLACE "\"" "_" FIRMWARE_VERSION "${FIRMWARE_VERSION}")
if(DICTATION_WIFI_ONLY)
  string(APPEND FIRMWARE_VERSION "+wifi-only")
endif()

set(APP_SRCS
  "main.c"
  "app/app_controller.c"
  "app/app_fsm.c"
  "app/config.c"
  "app/config_cmd.c"
  "audio/audio_i2s.c"
  "hw/button.c"
  "hw/button_scan.c"
  "hw/led_hw.c"
  "hw/led_pattern.c"
  "hw/sleep_mode.c"
  "hw/triple_press.c"
  "net/wifi_sta.c"
  "net/ws_protocol.c"
  "net/ws_transcribe.c"
  "net/ws_url.c"
  "util/device_log.c"
  "util/json_escape.c"
)

set(APP_REQUIRES
  esp_driver_gpio
  esp_driver_i2s
  esp_driver_rmt
  esp_wifi
  esp_netif
  esp_event
  esp_http_client
  nvs_flash
  esp_timer
  lwip
  esp_websocket_client
  espressif__cjson
  joltwallet__littlefs
)

if(NOT DICTATION_WIFI_ONLY)
  list(APPEND APP_SRCS
    "ble/ble_hid_kbd.c"
    "ble/ble_hid_lifecycle.c"
    "ble/ble_peer_mem.c"
    "ble/ble_reconnect.c"
    "hid/hid_keymap.c"
    "hid/voice_commands.c"
  )
  list(APPEND APP_REQUIRES
    esp_hid
    bt
  )
endif()

idf_component_register(
  SRCS ${APP_SRCS}
  INCLUDE_DIRS
    "."
    "app"
    "audio"
    "ble"
    "hid"
    "hw"
    "net"
    "util"
  REQUIRES ${APP_REQUIRES}
)
target_compile_definitions(${COMPONENT_LIB} PRIVATE
  FIRMWARE_VERSION="${FIRMWARE_VERSION}")
if(DICTATION_WIFI_ONLY)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE DICTATION_WIFI_ONLY=1)
endif()

cmake_minimum_required(VERSION 3.16)
project(esp32_dictation_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(MAIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../main")
set(MAIN_SUBDIRS app audio ble hid hw net util)
include_directories("${MAIN_DIR}")
foreach(subdir IN LISTS MAIN_SUBDIRS)
  include_directories("${MAIN_DIR}/${subdir}")
endforeach()

set(PURE_SRCS
  "${MAIN_DIR}/app/app_fsm.c"
  "${MAIN_DIR}/hw/led_pattern.c"
  "${MAIN_DIR}/hid/hid_keymap.c"
  "${MAIN_DIR}/app/config.c"
  "${MAIN_DIR}/ble/ble_hid_lifecycle.c"
  "${MAIN_DIR}/ble/ble_peer_mem.c"
  "${MAIN_DIR}/ble/ble_reconnect.c"
  "${MAIN_DIR}/net/ws_url.c"
  "${MAIN_DIR}/net/ws_protocol.c"
  "${MAIN_DIR}/util/device_log.c"
  "${MAIN_DIR}/util/json_escape.c"
)

function(add_host_test name src)
  add_executable(${name} ${src} ${PURE_SRCS})
  add_test(NAME ${name} COMMAND ${name})
endfunction()

enable_testing()

add_host_test(test_app_fsm test_app_fsm.c)
add_host_test(test_led_pattern test_led_pattern.c)
add_host_test(test_hid_keymap test_hid_keymap.c)
add_host_test(test_config test_config.c)
add_host_test(test_ble_hid_lifecycle test_ble_hid_lifecycle.c)
add_host_test(test_ble_peer_mem test_ble_peer_mem.c)
add_host_test(test_ble_reconnect test_ble_reconnect.c)
add_host_test(test_ws_url test_ws_url.c)
add_host_test(test_ws_protocol test_ws_protocol.c)
add_host_test(test_device_log test_device_log.c)

# sleep_mode.c depends on IDF APIs (esp_timer/esp_sleep/FreeRTOS); the stubs/
# tree shadows those headers for this target only, and the test fakes the clock.
add_host_test(test_sleep_mode test_sleep_mode.c)
target_sources(test_sleep_mode PRIVATE "${MAIN_DIR}/hw/sleep_mode.c")
target_include_directories(test_sleep_mode BEFORE PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/stubs")

# voice_commands.c logs via esp_log.h; stub it like test_sleep_mode.
add_host_test(test_voice_commands test_voice_commands.c)
target_sources(test_voice_commands PRIVATE "${MAIN_DIR}/hid/voice_commands.c")
target_include_directories(test_voice_commands BEFORE PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/stubs")

# config_cmd.c parses JSON via cJSON; compile the vendored IDF copy for this
# target only (config.c itself is already in PURE_SRCS).
set(CJSON_DIR "${MAIN_DIR}/../managed_components/espressif__cjson/cJSON" CACHE PATH "cJSON sources")
if(NOT EXISTS "${CJSON_DIR}/cJSON.c")
  message(FATAL_ERROR "Build firmware first or set -DCJSON_DIR to a cJSON source checkout")
endif()
add_host_test(test_config_cmd test_config_cmd.c)
target_sources(test_config_cmd PRIVATE
  "${MAIN_DIR}/app/config_cmd.c"
  "${CJSON_DIR}/cJSON.c")
target_include_directories(test_config_cmd BEFORE PRIVATE "${CJSON_DIR}")

add_host_test(test_buttons test_buttons.c)
target_compile_definitions(test_buttons PRIVATE DICTATION_WIFI_ONLY)
target_sources(test_buttons PRIVATE "${MAIN_DIR}/hw/button_scan.c" "${MAIN_DIR}/app/config_cmd.c" "${CJSON_DIR}/cJSON.c")
target_include_directories(test_buttons BEFORE PRIVATE "${CJSON_DIR}")

# Exercise the production controller, worker and NVS code with fake hardware.
foreach(variant ble wifi)
  set(target test_button_controller_${variant})
  add_executable(${target} test_button_controller.c
    "${MAIN_DIR}/app/app_controller.c" "${MAIN_DIR}/app/app_fsm.c"
    "${MAIN_DIR}/app/config.c" "${MAIN_DIR}/app/config_cmd.c"
    "${MAIN_DIR}/util/json_escape.c" "${CJSON_DIR}/cJSON.c")
  target_compile_definitions(${target} PRIVATE ESP_PLATFORM)
  if(variant STREQUAL "wifi")
    target_compile_definitions(${target} PRIVATE DICTATION_WIFI_ONLY)
  endif()
  target_include_directories(${target} BEFORE PRIVATE button_stubs stubs "${CJSON_DIR}")
  add_test(NAME ${target} COMMAND ${target})
endforeach()

add_executable(test_button_gpio test_button_gpio.c
  "${MAIN_DIR}/hw/button.c" "${MAIN_DIR}/hw/button_scan.c" "${MAIN_DIR}/hw/triple_press.c")
target_include_directories(test_button_gpio BEFORE PRIVATE button_stubs stubs)
add_test(NAME test_button_gpio COMMAND test_button_gpio)

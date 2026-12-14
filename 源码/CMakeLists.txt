#===============================================================================
# @brief    iot_project cmake file
# 物联网期末项目：AHT20 温湿度 + OLED + 按键控灯 + 华为云 MQTT 上报
#===============================================================================
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/wifi
    ${CMAKE_CURRENT_SOURCE_DIR}/cjson
    ${CMAKE_CURRENT_SOURCE_DIR}/environment
)

set(SOURCES "${SOURCES}"
    "${CMAKE_CURRENT_SOURCE_DIR}/iot_project.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/key_led.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/wifi/wifi_connect.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/cjson/cjson_demo.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/environment/aht20.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/environment/aht20_test.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/environment/ssd1306.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/environment/ssd1306_fonts.c"
    PARENT_SCOPE)

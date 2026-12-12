idf_component_register(
    SRCS
        "main.c"
        "dht22.c"
        "ssd1327.c"
        "ws2812.c"
        "wifi_http.c"
    INCLUDE_DIRS "."
    REQUIRES
        esp_driver_gpio
        esp_driver_spi
        esp_driver_rmt
        esp_timer
        esp_wifi
        esp_netif
        esp_event
        esp_http_server
        nvs_flash
)

# Load Wi-Fi credentials from .env if present (never committed to Git)
set(ENV_FILE "${CMAKE_SOURCE_DIR}/.env")
if(EXISTS "${ENV_FILE}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ENV_FILE}")
    file(STRINGS "${ENV_FILE}" ENV_LINES ENCODING UTF-8)
    foreach(LINE IN LISTS ENV_LINES)
        string(STRIP "${LINE}" LINE)
        if(LINE STREQUAL "" OR LINE MATCHES "^#")
            continue()
        endif()
        if(LINE MATCHES "^(WIFI_SSID|WIFI_PASS)=(.*)$")
            set(KEY "${CMAKE_MATCH_1}")
            set(VAL "${CMAKE_MATCH_2}")
            string(STRIP "${VAL}" VAL)
            string(REGEX REPLACE "^\"(.*)\"$" "\\1" VAL "${VAL}")
            string(REGEX REPLACE "^'(.*)'$" "\\1" VAL "${VAL}")
            target_compile_definitions(${COMPONENT_LIB} PRIVATE ${KEY}="${VAL}")
        endif()
    endforeach()
endif()

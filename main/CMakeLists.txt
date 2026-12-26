file(GLOB SRC core/*.c ui/*.c ui/fonts/*.c hw/*.c)
idf_component_register(SRCS main.c ${SRC}
    INCLUDE_DIRS . core ui hw
    REQUIRES lvgl bt nvs_flash esp_lcd esp_adc esp_driver_i2c esp_driver_spi esp_driver_gpio esp_timer)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)
if(DEFAULT_ENGLISH)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE DEFAULT_ENGLISH)
endif()

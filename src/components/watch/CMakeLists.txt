file(GLOB s ${CMAKE_CURRENT_SOURCE_DIR}/*.c)
idf_component_register(SRCS ${s} INCLUDE_DIRS "." REQUIRES face run bhy2 fatfs sdmmc esp_driver_sdspi bt nvs_flash esp_lcd esp_driver_i2c esp_driver_spi esp_driver_uart esp_driver_gpio esp_pm esp_timer esp_hw_support esp_wifi esp_netif esp_event esp_http_client esp-tls app_update mbedtls esp_app_format)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-misleading-indentation -Wno-format-truncation -Wno-missing-field-initializers)
set_source_files_properties(display.c PROPERTIES COMPILE_OPTIONS "-O2")

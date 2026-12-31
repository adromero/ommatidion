idf_component_register(SRCS "main.c" "diary.c" INCLUDE_DIRS "." EMBED_FILES "city.bin" REQUIRES face watch nvs_flash esp_app_format espcoredump)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-misleading-indentation -Wno-format-truncation -Wno-missing-field-initializers)

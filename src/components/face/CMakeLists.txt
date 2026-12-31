idf_component_register(SRCS "gfx.c" "map.c" "ui.c" INCLUDE_DIRS "." REQUIRES run)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wall -Wno-misleading-indentation -Wno-char-subscripts -Wno-format-truncation)

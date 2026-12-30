file(GLOB s ${CMAKE_CURRENT_SOURCE_DIR}/*.c)
idf_component_register(SRCS ${s} INCLUDE_DIRS ".")
target_compile_definitions(${COMPONENT_LIB} PUBLIC LUA_32BITS=1 LUAI_MAXCCALLS=60)
target_compile_options(${COMPONENT_LIB} PRIVATE -Os -w)

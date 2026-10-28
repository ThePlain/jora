# GLAD — generated OpenGL function loader.
add_library(glad STATIC glad/glad.c)
# glad.c includes <glad/glad.h>, glad.h includes <khrplatform.h>, pygl includes <glad.h>.
target_include_directories(glad PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/glad)
set_target_properties(glad PROPERTIES POSITION_INDEPENDENT_CODE ON)

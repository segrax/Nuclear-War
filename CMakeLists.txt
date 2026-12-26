cmake_minimum_required(VERSION 3.16)
project(nuclearwar C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

file(GLOB_RECURSE NW_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.c)
add_executable(nuclearwar WIN32 ${NW_SOURCES})
target_include_directories(nuclearwar PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(nuclearwar PRIVATE gdi32 user32 winmm ole32)

if(MSVC)
    # the original is 16-bit int C: the many short conversions are intended
    target_compile_options(nuclearwar PRIVATE /W3 /wd4244 /wd4267 /wd4305 /utf-8)
    target_compile_definitions(nuclearwar PRIVATE _CRT_SECURE_NO_WARNINGS)
    # a GUI-subsystem exe whose entry point is main() (src/main.c)
    target_link_options(nuclearwar PRIVATE /ENTRY:mainCRTStartup)
else()
    target_compile_options(nuclearwar PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-override-init
                           -Wno-missing-field-initializers)
endif()

# Local game files are optional at build time.
if(IS_DIRECTORY "${CMAKE_SOURCE_DIR}/assets")
    add_custom_command(TARGET nuclearwar POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:nuclearwar>/assets"
        VERBATIM)
endif()

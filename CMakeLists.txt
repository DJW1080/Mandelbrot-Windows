cmake_minimum_required(VERSION 3.20)
project(Mandelbrot VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8;/permissive->")
else()
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
endif()
if(MINGW)
    add_link_options(-static -Wl,--no-insert-timestamp $<$<CONFIG:Release>:-s>)
endif()

add_library(journey STATIC src/model.cpp src/launch.cpp)
target_include_directories(journey PUBLIC src)

include(CTest)
if(BUILD_TESTING)
    foreach(test preferences_tests model_tests launch_tests layout_tests refinement_tests)
        add_executable(${test} tests/${test}.cpp)
        target_link_libraries(${test} PRIVATE journey)
        add_test(NAME ${test} COMMAND ${test})
        set_tests_properties(${test} PROPERTIES LABELS "portable")
    endforeach()
endif()

if(WIN32)
    enable_language(RC)
    add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
                            WINVER=0x0A00 _WIN32_WINNT=0x0A00)
    if(MINGW)
        add_link_options(-municode)
    endif()
    add_executable(Mandelbrot WIN32 src/main.cpp src/export.cpp src/saver.cpp
                   src/appearance.cpp src/dialog.cpp src/renderer.cpp src/resource.rc)
    set_target_properties(Mandelbrot PROPERTIES SUFFIX ".scr")
    target_include_directories(Mandelbrot PRIVATE assets .)
    target_link_libraries(Mandelbrot PRIVATE journey opengl32 gdi32 user32 comctl32
                          advapi32 comdlg32 windowscodecs ole32 dwmapi gdiplus)
    # The resource script embeds our own manifest, icon and GLSL sources.
    if(MSVC)
        target_link_options(Mandelbrot PRIVATE /MANIFEST:NO)
    endif()
    set_property(SOURCE src/resource.rc PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/mandelbrot.ico"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/mandelbrot.manifest"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/fullscreen.vert"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/mandelbrot.frag"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/present.frag")

    install(TARGETS Mandelbrot RUNTIME DESTINATION .)
    install(FILES LICENSE README.md DESTINATION .)
    install(FILES docs/Settings.png DESTINATION docs)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_CHECKSUM SHA256)
    set(CPACK_PACKAGE_FILE_NAME "Mandelbrot-${PROJECT_VERSION}-Windows-${CMAKE_SYSTEM_PROCESSOR}")
    set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
    if(BUILD_TESTING)
        add_test(NAME package_tests COMMAND "${CMAKE_COMMAND}"
            "-DCONFIG=$<CONFIG>" "-DARCHIVE=${CPACK_PACKAGE_FILE_NAME}.zip"
            "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}" "-DSAVER=$<TARGET_FILE:Mandelbrot>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/package.cmake")
        add_executable(renderer_tests tests/renderer_tests.cpp src/renderer.cpp src/resource.rc)
        target_include_directories(renderer_tests PRIVATE assets .)
        target_link_libraries(renderer_tests PRIVATE journey opengl32 gdi32 user32)
        if(MSVC)
            target_link_options(renderer_tests PRIVATE /MANIFEST:NO)
        endif()
        add_test(NAME renderer_tests COMMAND renderer_tests)
        foreach(host preview_host settings_host fullscreen_host)
            add_executable(${host} tests/${host}.cpp)
            add_test(NAME ${host} COMMAND ${host} "$<TARGET_FILE:Mandelbrot>")
        endforeach()
        set_tests_properties(fullscreen_host PROPERTIES RUN_SERIAL TRUE)
        set_tests_properties(renderer_tests preview_host settings_host fullscreen_host
                             PROPERTIES LABELS "desktop" TIMEOUT 30)
    endif()
    include(CPack)
else()
    message(STATUS "Building portable tests only. Use the MinGW toolchain to build Mandelbrot.scr.")
endif()

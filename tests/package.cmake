# Test a fresh ZIP, including files referenced by the offline README.
cmake_minimum_required(VERSION 3.20)
set(output "${CMAKE_CURRENT_BINARY_DIR}/package-test")
execute_process(COMMAND "${CMAKE_CPACK_COMMAND}" --config CPackConfig.cmake
                -C "${CONFIG}" -B "${output}" COMMAND_ERROR_IS_FATAL ANY)
string(RANDOM LENGTH 12 id)
set(extracted "${output}/extracted-${id}")
file(ARCHIVE_EXTRACT INPUT "${output}/${ARCHIVE}" DESTINATION "${extracted}")
foreach(name IN ITEMS Mandelbrot.scr LICENSE README.md docs/Settings.png)
    if(name STREQUAL "Mandelbrot.scr")
        set(original "${SAVER}")
    else()
        set(original "${SOURCE}/${name}")
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
                    "${original}" "${extracted}/${name}" COMMAND_ERROR_IS_FATAL ANY)
endforeach()
file(REMOVE_RECURSE "${extracted}")

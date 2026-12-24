# Included by app/CMakeLists.txt and app/web/CMakeLists.txt.
# Help > About shows a build number (commits on this branch) and the short commit, read when cmake configures.
execute_process(COMMAND git rev-list --count HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
                OUTPUT_VARIABLE WWDOS_BUILD_NO OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
                OUTPUT_VARIABLE WWDOS_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/wwdos_app.cpp PROPERTIES COMPILE_DEFINITIONS
    "WWDOS_BUILD_NO=\"${WWDOS_BUILD_NO}\";WWDOS_COMMIT=\"${WWDOS_COMMIT}\"")

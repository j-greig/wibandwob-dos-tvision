# WibWob-DOS desktop for the browser. Added by kernel/CMakeLists.txt (WWDOS_WEB_APP).
# The files come from app/sources.cmake, the list the native target uses, less the native-only ones
# and plus their stand-ins in this directory. No tvterm-core, libvterm or OpenSSL here; api_ipc.cpp
# is compiled but the server never starts.
set(APP ${CMAKE_CURRENT_SOURCE_DIR}/..)
include(${APP}/sources.cmake)
set(WWDOS_WEB_SOURCES ${WWDOS_SOURCES})
list(REMOVE_ITEM WWDOS_WEB_SOURCES ${WWDOS_NATIVE_ONLY})
list(APPEND WWDOS_WEB_SOURCES ${WWDOS_WEB_STUBS})
list(TRANSFORM WWDOS_WEB_SOURCES PREPEND ${APP}/)
add_executable(wwdos ${WWDOS_WEB_SOURCES})
target_include_directories(wwdos PRIVATE ${APP})
target_compile_definitions(wwdos PRIVATE WWDOS_WASM=1)
include(${APP}/build_number.cmake)
target_compile_options(wwdos PRIVATE -Wno-deprecated-declarations -fexceptions)
target_link_libraries(wwdos PRIVATE tvision)
# The primer library is embedded in the wasm data segment, so the page needs no fetch.
target_link_options(wwdos PRIVATE ${WWDOS_WEB_LINK_FLAGS} -fexceptions
    "SHELL:--embed-file ${APP}/../modules/wibwob-2026/primers@/modules/wibwob-2026/primers"
    # what is behind a door (door_window.cpp)
    "SHELL:--embed-file ${APP}/../places@/places")
# the TR-808's recordings (13 short WAVs), mixed by the sound stream through WebAudio; a PDF plays no sound
if(NOT WWDOS_PDF)
    target_link_options(wwdos PRIVATE "SHELL:--embed-file ${APP}/../modules/tr808/samples@/modules/tr808/samples"
        # Scramble's theme (app/sound/tune.cpp); without it she arrives in silence
        "SHELL:--embed-file ${APP}/../tracks/scramble-theme.trk@/tracks/scramble-theme.trk")
endif()
set_target_properties(wwdos PROPERTIES SUFFIX ".js" RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

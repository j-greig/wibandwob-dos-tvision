cmake_minimum_required(VERSION 3.10)
project(wibwob-dos CXX C)
enable_testing()

# Build Turbo Vision library from submodule
# Disable examples — we only need the library
set(TV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(vendor/tvision)

# Turbo Vision draws a row of a window through a buffer as wide as the screen. On a desk with a camera a window can be
# wider, and was drawn cut off. The submodule is left as it is: one file of it is compiled from a copy with a longer buffer.
set(WW_DRIVERS ${CMAKE_CURRENT_SOURCE_DIR}/vendor/tvision/source/tvision/drivers.cpp)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${WW_DRIVERS})
file(READ ${WW_DRIVERS} WW_DRIVERS_TEXT)
string(REPLACE "TScreen::screenHeight), 80)" "TScreen::screenHeight), 1024)" WW_DRIVERS_WIDE "${WW_DRIVERS_TEXT}")
if(WW_DRIVERS_WIDE STREQUAL WW_DRIVERS_TEXT)
    message(FATAL_ERROR "vendor/tvision: TDrawBuffer has changed, see CMakeLists.txt")
endif()
file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/tvision-wide/drivers.cpp CONTENT "${WW_DRIVERS_WIDE}")
get_target_property(WW_TV_SOURCES tvision SOURCES)
list(FILTER WW_TV_SOURCES EXCLUDE REGEX "/tvision/drivers\\.cpp$")
set_property(TARGET tvision PROPERTY SOURCES ${WW_TV_SOURCES} ${CMAKE_CURRENT_BINARY_DIR}/tvision-wide/drivers.cpp)

# Build libvterm (C library used by tvterm-core for terminal emulation)
add_subdirectory(vendor/tvterm/deps/vterm EXCLUDE_FROM_ALL)

# Build tvterm-core library (terminal emulator widget for Turbo Vision)
# We build it ourselves rather than using tvterm's CMakeLists.txt to avoid
# a duplicate tvision target (tvterm bundles its own copy).
file(GLOB TVTERM_CORE_SRCS vendor/tvterm/source/tvterm-core/*.cc)
add_library(tvterm-core STATIC ${TVTERM_CORE_SRCS})
target_include_directories(tvterm-core PUBLIC
    ${CMAKE_SOURCE_DIR}/vendor/tvterm/include
)
target_link_libraries(tvterm-core PUBLIC tvision vterm)
if(NOT WIN32)
    find_library(UTIL_LIB util)
    if(UTIL_LIB)
        target_link_libraries(tvterm-core PUBLIC ${UTIL_LIB})
    endif()
    find_library(PTHREAD_LIB pthread)
    if(PTHREAD_LIB)
        target_link_libraries(tvterm-core PUBLIC ${PTHREAD_LIB})
    endif()
endif()

# Build wibwob-dos applications
add_subdirectory(app)

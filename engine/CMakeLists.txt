# SPDX-License-Identifier: GPL-3.0-or-later
find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc)
find_package(ZLIB REQUIRED)

# LatinIME's engine: every source file except its Java logging, which
# compat/log_utils.cpp replaces.
file(GLOB_RECURSE LATINIME_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/latinime/src/*.cpp)
list(REMOVE_ITEM LATINIME_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/latinime/src/utils/log_utils.cpp)

add_library(latinime-engine STATIC ${LATINIME_SOURCES} compat/log_utils.cpp)
# compat/ comes first so LatinIME's #include "jni.h" finds the stand-in.
target_include_directories(latinime-engine SYSTEM PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/compat
    ${CMAKE_CURRENT_SOURCE_DIR}/latinime/src)
target_link_libraries(latinime-engine PUBLIC PkgConfig::ICU)
set_target_properties(latinime-engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
# Upstream code: don't drown real warnings in its unused-parameter noise.
target_compile_options(latinime-engine PRIVATE -w)

add_library(driftwood-engine STATIC src/engine.cpp)
target_include_directories(driftwood-engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(driftwood-engine PUBLIC latinime-engine ZLIB::ZLIB)
set_target_properties(driftwood-engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(driftwood-engine PRIVATE -Wall -Wextra)

add_executable(driftwood-mkdict tools/driftwood-mkdict.cpp)
target_link_libraries(driftwood-mkdict PRIVATE driftwood-engine)

add_executable(driftwood-suggest tools/driftwood-suggest.cpp)
target_link_libraries(driftwood-suggest PRIVATE driftwood-engine)

install(TARGETS driftwood-mkdict driftwood-suggest RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# SPDX-License-Identifier: GPL-3.0-or-later
add_executable(engine_test engine_test.cpp)
target_link_libraries(engine_test PRIVATE driftwood-engine)
add_test(NAME engine COMMAND engine_test ${PROJECT_SOURCE_DIR}/dictionaries/source ${CMAKE_CURRENT_BINARY_DIR})

# SPDX-License-Identifier: GPL-3.0-or-later
# Builds a dictionary folder per word list in source/ at build time.
set(DRIFTWOOD_DICTIONARIES nb en_US en_GB CACHE STRING "Dictionaries to build")
set(DICT_OUTPUTS)
foreach(lang ${DRIFTWOOD_DICTIONARIES})
    set(src ${CMAKE_CURRENT_SOURCE_DIR}/source/${lang}_wordlist.combined.gz)
    set(out ${CMAKE_CURRENT_BINARY_DIR}/main_${lang}.dict)
    add_custom_command(
        OUTPUT ${out}/main_${lang}.dict.header
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${out}
        COMMAND driftwood-mkdict ${src} ${out}
        DEPENDS ${src} driftwood-mkdict
        COMMENT "Building dictionary ${lang}")
    list(APPEND DICT_OUTPUTS ${out}/main_${lang}.dict.header)
    install(DIRECTORY ${out} DESTINATION ${CMAKE_INSTALL_DATADIR}/driftwood/dictionaries)
endforeach()
add_custom_target(dictionaries ALL DEPENDS ${DICT_OUTPUTS})

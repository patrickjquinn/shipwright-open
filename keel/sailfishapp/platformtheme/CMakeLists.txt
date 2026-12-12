# SPDX-FileCopyrightText: 2026 apt-get-update <spam@neptune.one>
# SPDX-License-Identifier: MIT
#
# keel-theme: the Qt platform theme of Keel's direct mode (see keeltheme.cpp).
# Keel's launcher asks for it (QT_QPA_PLATFORMTHEME=keel); without it Qt uses
# its generic Unix theme. Built when Qt's GUI private headers are found.

set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 ${KEEL_QT_MIN_VERSION} QUIET COMPONENTS GuiPrivate)
if(NOT TARGET Qt6::GuiPrivate)
    message(WARNING "keel-theme: Qt GUI private headers missing; not built (apps keep Qt's generic theme)")
    return()
endif()

add_library(keel-theme MODULE keeltheme.cpp keel-theme.json)
target_link_libraries(keel-theme PRIVATE Qt6::GuiPrivate)
set_target_properties(keel-theme PROPERTIES
    PREFIX "lib"
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
    # Staged where tests point QT_PLUGIN_PATH.
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/platformthemes")

if(NOT DEFINED KEEL_QT_PLUGINS_INSTALL_DIR)
    get_target_property(_keel_qmake Qt6::qmake IMPORTED_LOCATION)
    execute_process(COMMAND "${_keel_qmake}" -query QT_INSTALL_PLUGINS
                    OUTPUT_VARIABLE _keel_qt_plugins OUTPUT_STRIP_TRAILING_WHITESPACE)
    set(KEEL_QT_PLUGINS_INSTALL_DIR "${_keel_qt_plugins}" CACHE PATH "Qt6 plugin directory to install into")
endif()
install(TARGETS keel-theme LIBRARY DESTINATION "${KEEL_QT_PLUGINS_INSTALL_DIR}/platformthemes")

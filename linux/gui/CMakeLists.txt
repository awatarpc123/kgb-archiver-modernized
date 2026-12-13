# kgb-archiver - the Qt 6 Widgets graphical interface of KGB Archiver 2 (Linux).
# Included from linux/CMakeLists.txt when KGB_BUILD_GUI is ON; uses the static library "kgbcodecs" of that file.

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC OFF)

find_package(Qt6 QUIET COMPONENTS Test)

# the engine facade: the only file that includes the archive engine (no Qt headers in it)
add_library(kgbguiengine STATIC engine.cpp)
target_compile_definitions(kgbguiengine PRIVATE KGB_HAVE_V3_LINUX=1)
target_compile_options(kgbguiengine PRIVATE -fwrapv -fno-strict-aliasing -w)
target_include_directories(kgbguiengine PRIVATE ${KGB_ROOT}/src)
target_link_libraries(kgbguiengine PUBLIC kgbcodecs OpenSSL::Crypto Threads::Threads)

# the interface (everything but main.cpp), as a library so that the tests can use it
set(KGB_GUI_SOURCES
  util.cpp theme.cpp progressdialog.cpp dialogs.cpp newarchivedialog.cpp extractdialog.cpp operations.cpp
  filelist.cpp mainwindow.cpp optionsdialog.cpp screenshots.cpp)
add_library(kgbgui STATIC ${KGB_GUI_SOURCES})
target_compile_definitions(kgbgui PUBLIC KGB_VERSION="${KGB_VERSION}")
target_include_directories(kgbgui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(kgbgui PRIVATE -Wall -Wno-unused-parameter)
target_link_libraries(kgbgui PUBLIC kgbguiengine Qt6::Widgets Qt6::Svg Qt6::DBus)

# resources: own icons, the application icon, the licence
set(KGB_ICON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/icons)
file(GLOB_RECURSE KGB_ICON_FILES RELATIVE ${KGB_ICON_DIR} ${KGB_ICON_DIR}/*.svg ${KGB_ICON_DIR}/*.png)
list(SORT KGB_ICON_FILES)
set(KGB_QRC "${CMAKE_CURRENT_BINARY_DIR}/kgb-resources.qrc")
set(KGB_QRC_TEXT "<RCC>\n  <qresource prefix=\"/icons\">\n")
foreach(f ${KGB_ICON_FILES})
  string(APPEND KGB_QRC_TEXT "    <file alias=\"${f}\">${KGB_ICON_DIR}/${f}</file>\n")
endforeach()
string(APPEND KGB_QRC_TEXT "  </qresource>\n  <qresource prefix=\"/legal\">\n    <file alias=\"LICENSE\">${KGB_ROOT}/LICENSE</file>\n  </qresource>\n</RCC>\n")
file(WRITE ${KGB_QRC} "${KGB_QRC_TEXT}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${KGB_ICON_DIR})
qt_add_resources(KGB_RESOURCES ${KGB_QRC})

# translations: Polish and English, compiled to .qm and embedded
set(KGB_TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/translations/kgb-archiver_pl.ts ${CMAKE_CURRENT_SOURCE_DIR}/translations/kgb-archiver_en.ts)

add_executable(kgb-archiver main.cpp ${KGB_RESOURCES})
target_link_libraries(kgb-archiver PRIVATE kgbgui)
target_compile_options(kgb-archiver PRIVATE -Wall)
qt_add_translations(kgb-archiver TS_FILES ${KGB_TS_FILES} RESOURCE_PREFIX /i18n LUPDATE_OPTIONS -locations none SOURCES main.cpp ${KGB_GUI_SOURCES})

# --- installation (component "gui") ---
install(TARGETS kgb-archiver RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT gui)
install(FILES data/kgb-archiver.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications COMPONENT gui)
install(FILES data/kgb-archiver-mime.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages RENAME kgb-archiver.xml COMPONENT gui)
install(FILES data/io.github.awatarpc123.kgb-archiver.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo COMPONENT gui)
install(FILES data/kgb-archiver-servicemenu.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/kio/servicemenus RENAME kgb-archiver.desktop COMPONENT gui)
install(FILES data/kgb-archiver-extract-servicemenu.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/kio/servicemenus RENAME kgb-archiver-extract.desktop COMPONENT gui)
install(FILES data/kgb-archiver-nautilus.py DESTINATION ${CMAKE_INSTALL_DATADIR}/nautilus-python/extensions RENAME kgb-archiver.py COMPONENT gui)
foreach(sz 16 32 48 64 128 256)
  install(FILES icons/hicolor/${sz}x${sz}/apps/kgb-archiver.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${sz}x${sz}/apps COMPONENT gui)
endforeach()
find_program(GZIP_PROGRAM_GUI gzip)
if(GZIP_PROGRAM_GUI)
  add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/kgb-archiver.1.gz
    COMMAND ${GZIP_PROGRAM_GUI} -9n -c ${CMAKE_CURRENT_SOURCE_DIR}/../man/kgb-archiver.1 > ${CMAKE_CURRENT_BINARY_DIR}/kgb-archiver.1.gz
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../man/kgb-archiver.1 VERBATIM)
  add_custom_target(kgb_archiver_man ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/kgb-archiver.1.gz)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/kgb-archiver.1.gz DESTINATION ${CMAKE_INSTALL_MANDIR}/man1 COMPONENT gui)
else()
  install(FILES ../man/kgb-archiver.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1 COMPONENT gui)
endif()
# the documentation directory of the GUI package is its own (kgb-archiver, not kgb)
install(FILES ../copyright DESTINATION share/doc/kgb-archiver COMPONENT gui)

# --- tests ---
if(Qt6Test_FOUND)
  add_executable(tst_gui tests/tst_gui.cpp ${KGB_RESOURCES})
  target_link_libraries(tst_gui PRIVATE kgbgui Qt6::Test)
  target_compile_definitions(tst_gui PRIVATE KGB_CLI="$<TARGET_FILE:kgb>")
  add_test(NAME gui-functional COMMAND tst_gui)
  set_tests_properties(gui-functional PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KGB_THEME=light" TIMEOUT 900)
endif()
find_program(KGB_BASH bash)
find_program(KGB_PYTHON python3)
if(KGB_BASH AND KGB_PYTHON)
  add_test(NAME cli-run-sh COMMAND ${KGB_BASH} ${KGB_ROOT}/linux/tests/run.sh $<TARGET_FILE:kgb>)
  set_tests_properties(cli-run-sh PROPERTIES TIMEOUT 1800 ENVIRONMENT "KGB_FAST=1")
endif()

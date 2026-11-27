cmake_minimum_required(VERSION 3.22)
project(Markleaf VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.6 REQUIRED COMPONENTS Widgets PrintSupport Network)
find_package(KF6SyntaxHighlighting 6.0 REQUIRED)
find_package(qtermwidget6 REQUIRED)
include(GNUInstallDirs)
include(CTest)

add_library(markleaf_core STATIC
    src/markdownfile.cpp src/markdownfile.h
    src/editor.cpp src/editor.h
    src/documentview.cpp src/documentview.h
    src/mainwindow.cpp src/mainwindow.h
    src/documents.cpp src/fileactions.cpp src/panels.cpp src/findbar.cpp src/appearance.cpp
    src/aipanel.cpp src/aipanel.h src/ainetwork.cpp src/terminal.cpp
)
target_link_libraries(markleaf_core PUBLIC Qt6::Widgets Qt6::PrintSupport Qt6::Network KF6::SyntaxHighlighting qtermwidget6)
target_include_directories(markleaf_core PUBLIC src)
target_compile_options(markleaf_core PRIVATE -Wall -Wextra -Wpedantic)
add_executable(markleaf src/main.cpp)
target_link_libraries(markleaf PRIVATE markleaf_core)
qt_add_resources(markleaf "assets" PREFIX "/" FILES assets/markleaf.svg assets/Welcome.md)

install(TARGETS markleaf RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES assets/io.github.markleaf.Markleaf.desktop DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)
install(FILES assets/markleaf.svg DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps)
install(FILES assets/Welcome.md README.md DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/markleaf)

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(markleaf_tests tests/app_test.cpp)
    target_link_libraries(markleaf_tests PRIVATE markleaf_core Qt6::Test)
    qt_add_resources(markleaf_tests "test-assets" PREFIX "/" FILES assets/markleaf.svg assets/Welcome.md)
    add_test(NAME markleaf_tests COMMAND markleaf_tests)
    set_tests_properties(markleaf_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 45)
    add_executable(markleaf_resource_probe tests/resource_probe.cpp)
    target_link_libraries(markleaf_resource_probe PRIVATE markleaf_core)
    qt_add_resources(markleaf_resource_probe "probe-assets" PREFIX "/" FILES assets/markleaf.svg assets/Welcome.md)
endif()

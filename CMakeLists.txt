cmake_minimum_required(VERSION 3.16)
project(lightcode VERSION 0.1.0 LANGUAGES C)

include(GNUInstallDirs)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK REQUIRED IMPORTED_TARGET gtk+-3.0)
pkg_check_modules(JSON REQUIRED IMPORTED_TARGET json-glib-1.0)
pkg_check_modules(VTE REQUIRED IMPORTED_TARGET vte-2.91)
pkg_check_modules(LUA REQUIRED IMPORTED_TARGET lua5.4)

set(LC_SOURCES
    src/main.c
    src/app.c
    src/window.c
    src/config.c
    src/theme.c
    src/utils.c
    src/syntax.c
    src/editor.c
    src/filetree.c
    src/palette.c
    src/settings.c
    src/terminal.c
    src/runner.c
    src/plugin.c
    src/lsp.c
    src/quickbar.c
    src/update.c
)

set(LC_UPDATE_URL "https://github.com/alexdavifogaca/Lightcodingtwo.git"
    CACHE STRING "Repositório git usado pelo auto-atualizador")

add_executable(lightcode ${LC_SOURCES})
target_include_directories(lightcode PRIVATE src)
target_compile_definitions(lightcode PRIVATE
    LC_VERSION="${PROJECT_VERSION}"
    LC_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/lightcode"
    LC_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    LC_UPDATE_URL="${LC_UPDATE_URL}"
)
target_compile_options(lightcode PRIVATE
    -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
)
target_link_libraries(lightcode PRIVATE
    PkgConfig::GTK
    PkgConfig::JSON
    PkgConfig::VTE
    PkgConfig::LUA
    m
)

install(TARGETS lightcode RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/lightcode.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/lightcode.appdata.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES data/lightcode.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(DIRECTORY plugins/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/lightcode/plugins)

enable_testing()
add_test(NAME version COMMAND lightcode --version)
set_tests_properties(version PROPERTIES
    PASS_REGULAR_EXPRESSION "LightCode ${PROJECT_VERSION}")

cmake_minimum_required(VERSION 3.21)
project(NexusStudio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(NEXUS_BUILD_TESTS "Собирать модульные тесты" ON)
option(NEXUS_BUILD_EXAMPLE_PLUGIN "Собирать пример плагина" ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Concurrent Network)
if(NEXUS_BUILD_TESTS)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
endif()

if(MSVC)
    add_compile_options(/utf-8 /permissive- /W3)
else()
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

file(GLOB_RECURSE NEXUS_CORE_SOURCES CONFIGURE_DEPENDS
    core/*.cpp core/*.h modules/*.cpp modules/*.h)
add_library(nexus_core STATIC ${NEXUS_CORE_SOURCES})
target_include_directories(nexus_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(nexus_core PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent Qt6::Network)
target_compile_definitions(nexus_core PUBLIC NEXUS_VERSION="${PROJECT_VERSION}")

file(GLOB_RECURSE NEXUS_UI_SOURCES CONFIGURE_DEPENDS ui/*.cpp ui/*.h)
add_library(nexus_ui STATIC ${NEXUS_UI_SOURCES})
target_link_libraries(nexus_ui PUBLIC nexus_core Qt6::Widgets)

set(NEXUS_APP_SOURCES main.cpp assets/resources.qrc)
if(WIN32 AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/app.rc)
    list(APPEND NEXUS_APP_SOURCES packaging/windows/app.rc)
endif()
add_executable(nexus_studio WIN32 ${NEXUS_APP_SOURCES})
target_link_libraries(nexus_studio PRIVATE nexus_ui)
set_target_properties(nexus_studio PROPERTIES OUTPUT_NAME "NexusStudio")

if(NEXUS_BUILD_EXAMPLE_PLUGIN)
    add_subdirectory(plugins/example_star)
endif()

install(TARGETS nexus_studio RUNTIME DESTINATION .)
if(NEXUS_BUILD_EXAMPLE_PLUGIN)
    install(TARGETS nexus_example_star LIBRARY DESTINATION plugins RUNTIME DESTINATION plugins)
endif()

if(NEXUS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Игровой движок NEXUS Engine (отдельный проект на чистом C++, без Qt)
option(NEXUS_BUILD_ENGINE "Собирать игровой движок и его тесты" ON)
if(NEXUS_BUILD_ENGINE)
    add_subdirectory(engine)
    add_subdirectory(game)
endif()

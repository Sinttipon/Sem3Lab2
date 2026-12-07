cmake_minimum_required(VERSION 3.16)
project(Sem3Lab2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(lab2 INTERFACE)
target_include_directories(lab2 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(test_lab2 tests/test_lab2.cpp)
target_link_libraries(test_lab2 PRIVATE lab2)
if (MSVC)
    target_compile_options(test_lab2 PRIVATE /W4 /utf-8)
else()
    target_compile_options(test_lab2 PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(LAB2_GUI "Build Qt GUI" OFF)
if (LAB2_GUI)
    find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
    set(CMAKE_AUTOMOC ON)
    add_executable(lab2_gui
        gui/main.cpp
        gui/MainWindow.cpp gui/MainWindow.hpp
        gui/DataTab.cpp gui/DataTab.hpp
        gui/SearchTab.cpp gui/SearchTab.hpp
        gui/CacheTab.cpp gui/CacheTab.hpp
        gui/ExperimentTab.cpp gui/ExperimentTab.hpp
        gui/BarChart.hpp gui/Text.hpp)
    target_link_libraries(lab2_gui PRIVATE lab2 Qt${QT_VERSION_MAJOR}::Widgets)
    target_include_directories(lab2_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/gui)
    if (MSVC)
        target_compile_options(lab2_gui PRIVATE /W4 /utf-8)
    else()
        target_compile_options(lab2_gui PRIVATE -Wall -Wextra)
    endif()
    set_target_properties(lab2_gui PROPERTIES WIN32_EXECUTABLE ON)
endif()

enable_testing()
add_test(NAME lab2 COMMAND test_lab2)

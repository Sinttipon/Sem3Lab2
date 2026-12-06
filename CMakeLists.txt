cmake_minimum_required(VERSION 3.16)
project(Sem3Lab2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Структуры данных только из заголовков.
add_library(lab2 INTERFACE)
target_include_directories(lab2 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

option(LAB2_SANITIZERS "Сборка тестов с ASan/UBSan (g++/clang)" OFF)

add_executable(test_lab2 tests/test_lab2.cpp)
target_link_libraries(test_lab2 PRIVATE lab2)
if (MSVC)
    target_compile_options(test_lab2 PRIVATE /W4 /utf-8)
else()
    target_compile_options(test_lab2 PRIVATE -Wall -Wextra -Wpedantic)
    if (LAB2_SANITIZERS)
        target_compile_options(test_lab2 PRIVATE -fsanitize=address,undefined -g)
        target_link_options(test_lab2 PRIVATE -fsanitize=address,undefined)
    endif()
endif()

add_executable(test_app tests/test_app.cpp)
target_link_libraries(test_app PRIVATE lab2)
if (MSVC)
    target_compile_options(test_app PRIVATE /W4 /utf-8)
else()
    target_compile_options(test_app PRIVATE -Wall -Wextra -Wpedantic)
    if (LAB2_SANITIZERS)
        target_compile_options(test_app PRIVATE -fsanitize=address,undefined -g)
        target_link_options(test_app PRIVATE -fsanitize=address,undefined)
    endif()
endif()

# Окно на Qt (Widgets). Включается явно: для тестов Qt не нужен.
#   cmake -S . -B build -DLAB2_GUI=ON
# Подойдёт Qt 6 или Qt 5; если CMake не находит Qt, укажите -DCMAKE_PREFIX_PATH=<путь к Qt>.
option(LAB2_GUI "Собрать окно на Qt Widgets" OFF)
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
add_test(NAME app COMMAND test_app)

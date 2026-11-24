cmake_minimum_required(VERSION 3.16)
project(Lab2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# --- Поиск пакетов ---
find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(GTest REQUIRED)

# --- Библиотека с основной логикой ---
add_library(core STATIC
    include/DynamicArray.hpp
    include/Exceptions.hpp
    include/HashTable.hpp
    include/Hashing.hpp
    include/IDictionary.hpp
    include/IIterator.hpp
    include/LinkedList.hpp
    include/LRUCache.hpp
    include/Pair.hpp
    include/Person.hpp
    include/PersonFile.hpp
    include/Tuple.hpp
    include/AttributeIndex.hpp
    include/CachedReader.hpp
)
target_include_directories(core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# --- Тесты ---
enable_testing()
add_executable(tests tests/tests.cpp)
target_link_libraries(tests PRIVATE core GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(tests)

# --- GUI Приложение ---
add_executable(app_gui
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.hpp
)
# Привязываем GUI к логике, к Qt и указываем путь к src
target_link_libraries(app_gui PRIVATE core Qt6::Widgets)
target_include_directories(app_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
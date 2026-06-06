cmake_minimum_required(VERSION 3.14)
project(AsciiArtConverter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

#Автоматическая загрузка библиотеки stb_image
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb
    GIT_TAG        master
)
FetchContent_MakeAvailable(stb)

add_library(stb_image INTERFACE)
target_include_directories(stb_image INTERFACE ${stb_SOURCE_DIR})

#Автоматическая загрузка фреймворка Doctest для юнит-тестирования
FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest
    GIT_TAG        master
)
FetchContent_MakeAvailable(doctest)

#Главное приложение
add_executable(ascii_converter main.cpp)
target_link_libraries(ascii_converter PRIVATE stb_image)

#Поддержка CTest и сборка тестового исполняемого файла
enable_testing()
add_executable(ascii_tests ascii_tests.cpp)
target_link_libraries(ascii_tests PRIVATE doctest::doctest stb_image)
add_test(NAME RunProjectTests COMMAND ascii_tests)

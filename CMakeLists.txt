cmake_minimum_required(VERSION 3.10)
project(student-projects LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Основное приложение
add_executable(student-projects main.cpp)

# Модульные и интеграционные тесты
enable_testing()
add_executable(run_tests tests.cpp)
add_test(NAME StudentProjectsTests COMMAND run_tests)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(student-projects PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(run_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

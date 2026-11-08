cmake_minimum_required(VERSION 3.31)
project(ssu VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.11 REQUIRED COMPONENTS Core Concurrent DBus Network Sql Test Widgets)
find_package(OpenSSL 3.5 REQUIRED)
find_package(KF6ColorScheme REQUIRED)
find_package(KF6WidgetsAddons REQUIRED)
qt_standard_project_setup(REQUIRES 6.11)

option(SSU_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(SSU_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Werror=return-type)
add_compile_definitions(QT_NO_KEYWORDS QT_NO_CAST_FROM_ASCII QT_STRICT_ITERATORS)

add_subdirectory(src/core)
add_subdirectory(src/cli)
add_subdirectory(src/app)

enable_testing()
add_subdirectory(tests)

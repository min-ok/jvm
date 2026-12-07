cmake_minimum_required(VERSION 3.16)
project(vm LANGUAGES CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(vm_core
    src/core/vm.cpp
    src/heap/heap.cpp
)
target_include_directories(vm_core PUBLIC src)


add_library(vm_loader src/loader/loader.cpp)
target_link_libraries(vm_loader PUBLIC vm_core)


add_library(vm_compiler src/compiler/parser.cpp)
target_include_directories(vm_compiler PUBLIC src)

add_executable(parser_smoke_test src/compiler/parser_smoke_test.cpp)
target_link_libraries(parser_smoke_test PRIVATE vm_compiler)
add_test(NAME parser_smoke_test COMMAND parser_smoke_test)

add_executable(vm src/main.cpp)
target_link_libraries(vm PRIVATE vm_core vm_loader)

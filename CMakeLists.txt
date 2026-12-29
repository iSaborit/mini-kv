cmake_minimum_required(VERSION 3.16)
project(mini_kv LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MINI_KV_ENABLE_SANITIZERS "Enable ASan and UBSan" ON)

add_library(mini_kv_lib
    src/kv_store.cpp
    src/cli.cpp
)
target_include_directories(mini_kv_lib PUBLIC include)
target_compile_options(mini_kv_lib PUBLIC -Wall -Wextra -Werror -Wpedantic)

if(MINI_KV_ENABLE_SANITIZERS)
    target_compile_options(mini_kv_lib PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mini_kv_lib PUBLIC -fsanitize=address,undefined)
endif()

add_executable(mini_kv src/main.cpp)
target_link_libraries(mini_kv PRIVATE mini_kv_lib)

enable_testing()

add_executable(test_kv_store tests/test_kv_store.cpp)
target_link_libraries(test_kv_store PRIVATE mini_kv_lib)
add_test(NAME kv_store_tests COMMAND test_kv_store)

add_executable(bench_kv_store tests/bench_kv_store.cpp)
target_link_libraries(bench_kv_store PRIVATE mini_kv_lib)

CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Werror -Wpedantic -Iinclude
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1

BUILD_DIR := build
CORE_SRCS := src/kv_store.cpp src/cli.cpp

.PHONY: all build test bench asan clean

all: build

build:
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) src/main.cpp -o $(BUILD_DIR)/mini_kv

test:
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(SANFLAGS) $(CORE_SRCS) tests/test_kv_store.cpp -o $(BUILD_DIR)/test_kv_store
	./$(BUILD_DIR)/test_kv_store

bench:
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) tests/bench_kv_store.cpp -o $(BUILD_DIR)/bench_kv_store
	./$(BUILD_DIR)/bench_kv_store

asan:
	mkdir -p $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(SANFLAGS) $(CORE_SRCS) src/main.cpp -o $(BUILD_DIR)/mini_kv_asan

clean:
	rm -rf $(BUILD_DIR)

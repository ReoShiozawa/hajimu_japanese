ICU_PREFIX ?= $(firstword $(wildcard /opt/homebrew/opt/icu4c /usr/local/opt/icu4c /usr))
LDLIBS += -L$(ICU_PREFIX)/lib -licui18n -licuuc -licudata -framework CoreFoundation
HAJIMU ?= ../../../jp/nihongo
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++17
TARGET := hajimu_japanese.hjp
.PHONY: all test
all: $(TARGET)
$(TARGET): plugin.cpp $(wildcard *.hpp *.h) Makefile
	$(CXX) $(CXXFLAGS) -I. -isystem $(ICU_PREFIX)/include -fPIC -shared plugin.cpp $(LDLIBS) -o $@
test: all
	python3 tests/regression.py "$(HAJIMU)"

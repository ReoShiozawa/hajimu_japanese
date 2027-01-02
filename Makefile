ifeq ($(shell uname -s),Darwin)
ICU_PREFIX ?= $(firstword $(wildcard /opt/homebrew/opt/icu4c /usr/local/opt/icu4c /usr))
CPPFLAGS += -isystem $(ICU_PREFIX)/include
LDLIBS += -L$(ICU_PREFIX)/lib -licui18n -licuuc -licudata
ifneq ($(PORTABLE_READING),1)
LDLIBS += -framework CoreFoundation
else
CPPFLAGS += -DHAJIMU_PORTABLE_READING
export PORTABLE_READING
endif
else ifeq ($(OS),Windows_NT)
LDLIBS += -licuin -licuuc -licudt
else
LDLIBS += -licui18n -licuuc -licudata
endif
HAJIMU ?= ../../../jp/nihongo
PYTHON ?= python3
ifeq ($(OS),Windows_NT)
CPPFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
else
PICFLAGS := -fPIC
endif
CXXFLAGS ?= -O2 -Wall -Wextra -std=c++17
TARGET := hajimu_japanese.hjp
.PHONY: all test
all: $(TARGET)
$(TARGET): plugin.cpp $(wildcard *.hpp *.h) Makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -I. $(PICFLAGS) -shared plugin.cpp $(LDFLAGS) $(LDLIBS) -o $@
test: all
	"$(PYTHON)" tests/regression.py "$(HAJIMU)"

# JS is optional: verify web consumers' UTF-16 slice/Intl.Segmenter parity.
.PHONY: test-js
test-js: all
	node tests/source_coordinates.mjs "$(HAJIMU)"

.PHONY: test-profiles
test-profiles: all
	node tests/compat_profiles.mjs "$(HAJIMU)"

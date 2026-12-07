RACK_DIR ?= ../Rack-SDK

SOURCES += src/Perry2600.cpp
DISTRIBUTABLES += LICENSE res

include $(RACK_DIR)/plugin.mk

.PHONY: test
test:
	mkdir -p build/tests
	$(CXX) -std=c++11 -Wall -Wextra -Wpedantic -O2 tests/voice.cpp -o build/tests/voice
	./build/tests/voice

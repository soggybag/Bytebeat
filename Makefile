# Bytebeat build. The repository root is the VCV Rack plugin; the desktop tools and tests share the same core.
#
# VCV Rack plugin (Rack SDK: sdk/Rack-SDK, else CVSpeak's copy, or set RACK_DIR):
#   make               build the plugin (plugin.dylib)
#   make vcv-link      symlink this folder into Rack's plugin folder (then quit Rack, `make`, reopen)
#   make dist          package dist/Bytebeat-<version>-<os>-<cpu>.vcvplugin
#
# Desktop (shared core, no Rack needed):
#   make test          build and run the unit tests
#   make test-ubsan    the same with -fsanitize=undefined,address (catches x % 0, bad shifts)
#   make render        build/render/eqNN.wav for every equation, and fx.wav
#   make web-serve     the equation editor page at http://127.0.0.1:8124 (web/)
#   make web-test      its compiler and preview against the shared core
#   make panel         regenerate res/Bytebeat.svg + src/panel_layout.hpp from tools/make_panel.py
#   make panel-preview  same, plus build/panel_preview.png with component outlines (macOS)
#
# Firmware (Pico SDK: sdk/pico-sdk, else CVSpeak's copy; see firmware/README.md):
#   make firmware         build/firmware/bytebeat.uf2 (the module)
#   make firmware-hwtest  build/firmware-hwtest/bytebeat_hwtest.uf2 (board bring-up test)
#   make firmware-bench   build/firmware-bench/bytebeat_bench.uf2 (bare Pico 2: timing + flash check)

ifneq ($(wildcard sdk/Rack-SDK/plugin.mk),)
RACK_DIR ?= sdk/Rack-SDK
else
RACK_DIR ?= ../CVSpeak/sdk/Rack-SDK
endif

FLAGS += -Idsp/include
SOURCES += $(wildcard src/*.cpp)
DISTRIBUTABLES += res
DISTRIBUTABLES += $(wildcard LICENSE*)

ifneq ($(wildcard $(RACK_DIR)/plugin.mk),)
include $(RACK_DIR)/plugin.mk
CXXFLAGS := $(filter-out -std=c++11,$(CXXFLAGS)) -std=c++17
ifdef ARCH_MAC
CXXFLAGS += -Wno-\#warnings
endif
else
all dist install dep:
	@echo "Rack SDK not found at '$(RACK_DIR)'. Set RACK_DIR."; exit 1
clean:
	rm -rf build
endif

# ---- Desktop tools and tests ---------------------------------------------------

DESKTOP_CXX ?= c++
DESKTOP_CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wdouble-promotion -Idsp/include
DESKTOP := build/desktop
DSP_SRC := $(wildcard dsp/src/*.cpp)
DSP_HDR := $(wildcard dsp/include/bytebeat/*.h)

RACK_USER_DIR_MAC ?= $(HOME)/Library/Application Support/Rack2
RACK_PLUGINS := $(RACK_USER_DIR_MAC)/plugins-mac-arm64

.PHONY: web web-test web-serve test test-ubsan render panel panel-preview vcv-link firmware firmware-hwtest firmware-bench

$(DESKTOP)/tests: tests/test_main.cpp firmware/src/steady.h $(DSP_SRC) $(DSP_HDR)
	@mkdir -p $(@D)
	$(DESKTOP_CXX) $(DESKTOP_CXXFLAGS) -o $@ tests/test_main.cpp $(DSP_SRC)

$(DESKTOP)/tests-ubsan: tests/test_main.cpp firmware/src/steady.h $(DSP_SRC) $(DSP_HDR)
	@mkdir -p $(@D)
	$(DESKTOP_CXX) $(DESKTOP_CXXFLAGS) -O1 -g -fsanitize=undefined,address -fno-sanitize-recover=undefined -o $@ tests/test_main.cpp $(DSP_SRC)

$(DESKTOP)/render: tools/render.cpp $(DSP_SRC) $(DSP_HDR)
	@mkdir -p $(@D)
	$(DESKTOP_CXX) $(DESKTOP_CXXFLAGS) -o $@ tools/render.cpp $(DSP_SRC)

# ---- Equation editor page (web/): plain files, and the guide made from docs/Writing Equations.md ----
web:
	@mkdir -p build/web
	cp web/*.html web/*.css web/*.js build/web/
	node tools/make_guide.mjs 'docs/Writing Equations.md' build/web/guide.html
	node tools/make_guide.mjs docs/Functions.md build/web/functions.html

web-serve: web
	python3 -m http.server 8124 --bind 127.0.0.1 --directory build/web

$(DESKTOP)/run_set: tools/run_set.cpp $(DSP_SRC) $(DSP_HDR)
	@mkdir -p $(@D)
	$(DESKTOP_CXX) $(DESKTOP_CXXFLAGS) -fsanitize=undefined,address -fno-sanitize-recover=undefined -o $@ tools/run_set.cpp $(DSP_SRC)

# The page's compiler and preview against the module's code.
web-test: $(DESKTOP)/run_set
	@mkdir -p build/web-test
	@cp web/*.js web/test.mjs build/web-test/; echo '{"type":"module"}' > build/web-test/package.json
	node build/web-test/test.mjs

test: $(DESKTOP)/tests
	./$(DESKTOP)/tests

test-ubsan: $(DESKTOP)/tests-ubsan
	./$(DESKTOP)/tests-ubsan

render: $(DESKTOP)/render
	./$(DESKTOP)/render

panel:
	python3 tools/make_panel.py

PICO_SDK ?= $(if $(wildcard sdk/pico-sdk),$(CURDIR)/sdk/pico-sdk,$(abspath ../CVSpeak/sdk/pico-sdk))

firmware:
	cmake -S firmware -B build/firmware -DPICO_SDK_PATH=$(PICO_SDK)
	cmake --build build/firmware -j8 --target bytebeat
	python3 tools/check_uf2.py build/firmware/bytebeat.uf2

firmware-hwtest:
	cmake -S firmware -B build/firmware-hwtest -DPICO_SDK_PATH=$(PICO_SDK)
	cmake --build build/firmware-hwtest -j8 --target bytebeat_hwtest
	python3 tools/check_uf2.py build/firmware-hwtest/bytebeat_hwtest.uf2

firmware-bench:
	cmake -S firmware -B build/firmware-bench -DPICO_SDK_PATH=$(PICO_SDK)
	cmake --build build/firmware-bench -j8 --target bytebeat_bench
	python3 tools/check_uf2.py build/firmware-bench/bytebeat_bench.uf2

panel-preview:
	python3 tools/make_panel.py --preview

vcv-link: all
	mkdir -p "$(RACK_PLUGINS)"
	rm -rf "$(RACK_PLUGINS)/Bytebeat" "$(RACK_PLUGINS)"/Bytebeat-*.vcvplugin
	ln -s "$(CURDIR)" "$(RACK_PLUGINS)/Bytebeat"
	@echo "Linked. From now on: quit Rack, 'make', reopen Rack."

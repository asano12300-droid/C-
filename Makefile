CXX ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Iinclude -Iruntime -Iimport -Ibuild

VERSION ?= 1.2.1

PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin
NANO_DIR ?= $(HOME)/.nano
RYU_DEFAULT_PACKAGE_DIR ?= $(PREFIX)/share/ryuc/package

CPPFLAGS_DEFS := \
	-DRYU_VERSION=\"$(VERSION)\" \
	-DRYU_DEFAULT_PACKAGE_DIR=\"$(RYU_DEFAULT_PACKAGE_DIR)\"

TARGET := build/ryuc
SRCS := bin/ryuc.cpp src/codegen_cpp.cpp
OBJS := $(patsubst %.cpp,build/obj/%.o,$(SRCS))

HDRS := \
	include/ast.hpp \
	include/ryu_frontend.hpp \
	include/codegen_cpp.hpp \
	include/pkg_manager.hpp \
	include/type_checker.hpp \
	runtime/ryu_runtime.hpp \
	import/import.hpp \
	import/modules/json/json.hpp \
	import/modules/os/os.hpp \
	import/modules/datetime/datetime.hpp \
	import/modules/time/time.hpp \
	import/modules/sys/sys.hpp

EMBED_H := build/embedded_assets.hpp
EMBED_DEPS := \
	scripts/gen_embedded.py \
	import/import.hpp \
	import/modules/os/os.hpp \
	import/modules/json/json.hpp \
	import/modules/datetime/datetime.hpp \
	import/modules/time/time.hpp \
	import/modules/sys/sys.hpp \
	runtime/ryu_runtime.hpp

.PHONY: all rebuild clean clean-build install uninstall

all: rebuild

rebuild:
	$(MAKE) clean
	$(MAKE) install

$(EMBED_H): $(EMBED_DEPS)
	python3 scripts/gen_embedded.py

$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

build/obj/%.o: %.cpp $(HDRS) $(EMBED_H) Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS_DEFS) -c $< -o $@

clean-build:
	rm -rf build

clean: clean-build uninstall

install: $(TARGET)
	@mkdir -p $(BINDIR) $(NANO_DIR)
	install -m 755 $(TARGET) $(BINDIR)/ryuc
	@if [ -f editors/nano/ryu.nanorc ]; then \
		install -m 644 editors/nano/ryu.nanorc $(NANO_DIR)/ryu.nanorc; \
	elif [ -f editors/ryu.nanorc ]; then \
		install -m 644 editors/ryu.nanorc $(NANO_DIR)/ryu.nanorc; \
	fi
	
uninstall:
	rm -f $(BINDIR)/ryuc

CXX ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Iinclude -Iruntime -Iimport -Ibuild

VERSION ?= 1.2.0

PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin
NANO_DIR ?= $(HOME)/.nano
RYU_DEFAULT_PACKAGE_DIR ?= $(PREFIX)/share/ryuc/package

CPPFLAGS_DEFS := \
	-DRYU_VERSION=\"$(VERSION)\" \
	-DRYU_DEFAULT_PACKAGE_DIR=\"$(RYU_DEFAULT_PACKAGE_DIR)\"

TARGET := build/ryuc
SRCS := bin/ryuc.cpp src/codegen_cpp.cpp
OBJS := $(SRCS:.cpp=.o)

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
	import/modules/time/time.hpp

EMBED_H := build/embedded_assets.hpp
EMBED_DEPS := \
	scripts/gen_embedded.py \
	import/import.hpp \
	import/modules/os/os.hpp \
	import/modules/json/json.hpp \
	import/modules/datetime/datetime.hpp \
	import/modules/time/time.hpp \
	runtime/ryu_runtime.hpp

.PHONY: all clean install uninstall

all: $(TARGET)

$(EMBED_H): $(EMBED_DEPS)
	python3 scripts/gen_embedded.py

$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

%.o: %.cpp $(HDRS) $(EMBED_H) Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS_DEFS) -c $< -o $@

clean:
	rm -rf build

install: $(TARGET)
	@mkdir -p $(BINDIR) $(NANO_DIR)
	install -m 755 $(TARGET) $(BINDIR)/ryuc
	@if [ -f editors/nano/ryu.nanorc ]; then \
		install -m 644 editors/nano/ryu.nanorc $(NANO_DIR)/ryu.nanorc; \
	elif [ -f editors/ryu.nanorc ]; then \
		install -m 644 editors/ryu.nanorc $(NANO_DIR)/ryu.nanorc; \
	fi
	@rm -rf $(PREFIX)/opt/ryu-lang

uninstall:
	rm -f $(BINDIR)/ryuc

# kilix-embed-pane. `make test` builds the library and runs every test.
# Each layer adds its own objects and tests below; see PLAN.md for owners.

.DEFAULT_GOAL := all
CC ?= cc
CFLAGS ?= -O2 -g
override CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror -fPIC -Iinclude
BUILD ?= build$(if $(filter 1,$(SYSTEM_FONT)),-system)$(if $(strip $(NEURONTE_SDK)),-neuronte)
PYTHON ?= python3

# Source layer
SOURCE_OBJS = $(BUILD)/source_map.o $(BUILD)/source_rc.o
SOURCE_TESTS = $(BUILD)/test_source

# Draw core has no external dependencies. Select adapters at build time.
DRAW_OBJS = $(BUILD)/draw.o $(BUILD)/draw_cells.o
SYSTEM_FONT ?= 0
ifeq ($(SYSTEM_FONT),1)
DRAW_OBJS += $(BUILD)/render_system.o
$(BUILD)/render_system.o: CPPFLAGS += $(shell pkg-config --cflags fontconfig freetype2)
DRAW_LIBS += $(shell pkg-config --libs fontconfig freetype2)
DRAW_TEST_FLAGS += -DTEST_SYSTEM_FONT
endif
ifneq ($(strip $(NEURONTE_SDK)),)
DRAW_OBJS += $(BUILD)/render_neuronte.o
$(BUILD)/render_neuronte.o: CPPFLAGS += -I$(NEURONTE_SDK)/include
DRAW_LIBS += $(NEURONTE_SDK)/build/libneuronte-sdk.a -ldl -lm
DRAW_TEST_FLAGS += -DTEST_NEURONTE -I$(NEURONTE_SDK)/include
endif

OBJS = $(SOURCE_OBJS) $(DRAW_OBJS)
C_TESTS = $(SOURCE_TESTS) $(BUILD)/test_draw

all: $(BUILD)/libkilix-embed-pane.a $(BUILD)/libkilix-embed-pane.so

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: src/%.c include/*.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(BUILD)/libkilix-embed-pane.a: $(OBJS)
	$(AR) rcs $@ $^

$(BUILD)/libkilix-embed-pane.so: $(OBJS)
	$(CC) $(LDFLAGS) -shared -o $@ $(OBJS) $(DRAW_LIBS)

$(BUILD)/test_%: tests/%.c $(BUILD)/libkilix-embed-pane.a
	$(CC) $(CFLAGS) -o $@ $< $(BUILD)/libkilix-embed-pane.a $(LDLIBS)

test: $(C_TESTS)
	@for t in $(C_TESTS); do echo "== $$t"; "$$t" || exit 1; done
	$(PYTHON) -I -m unittest discover -s tests -p 'test_python.py'

clean:
	rm -rf $(BUILD)

.PHONY: all test clean

$(BUILD)/test_source: LDLIBS += -lpthread

ifneq ($(strip $(NEURONTE_SDK)),)
$(BUILD)/render_neuronte.o: $(NEURONTE_SDK)/include/neuronte_sdk.h
$(BUILD)/libkilix-embed-pane.so $(BUILD)/test_draw: $(NEURONTE_SDK)/build/libneuronte-sdk.a
endif
$(DRAW_OBJS): src/draw_internal.h
$(BUILD)/test_draw: private CFLAGS += $(DRAW_TEST_FLAGS)
$(BUILD)/test_draw: LDLIBS += $(DRAW_LIBS)

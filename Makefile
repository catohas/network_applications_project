CXX := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
            -Wformat=2 -Wcast-align -Wnull-dereference -Wdouble-promotion -Werror=vla

LDFLAGS := -lssl -lcrypto

SRC_DIR := src
SRCS := $(shell find $(SRC_DIR) -name '*.cc')
OBJS := $(SRCS:.cc=.o)

TARGET := secret

BUILD_DIR_RELEASE := build/release
BUILD_DIR_DEBUG := build/debug
BUILD_DIR_ASAN := build/asan

OBJS_RELEASE := $(patsubst $(SRC_DIR)/%.cc,$(BUILD_DIR_RELEASE)/%.o,$(SRCS))
OBJS_DEBUG := $(patsubst $(SRC_DIR)/%.cc,$(BUILD_DIR_DEBUG)/%.o,$(SRCS))
OBJS_ASAN := $(patsubst $(SRC_DIR)/%.cc,$(BUILD_DIR_ASAN)/%.o,$(SRCS))

.PHONY: all
all: release

.PHONY: release
release: CXXFLAGS += -O2 -DNDEBUG
release: $(TARGET)

$(TARGET): $(OBJS_RELEASE)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR_RELEASE)/%.o: $(SRC_DIR)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

.PHONY: dev
dev: CXXFLAGS += -O0 -g -DDEBUG
dev: $(TARGET)_debug

$(TARGET)_debug: $(OBJS_DEBUG)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR_DEBUG)/%.o: $(SRC_DIR)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

.PHONY: asan
asan: CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
asan: LDFLAGS += -fsanitize=address,undefined
asan: $(TARGET)_asan

$(TARGET)_asan: $(OBJS_ASAN)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR_ASAN)/%.o: $(SRC_DIR)/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

.PHONY: clean
clean:
	rm -rf build $(TARGET) $(TARGET)_debug $(TARGET)_asan

.PHONY: deploy
deploy:
	@echo "Creating archive..."
	tar czf secret.tar.gz src/ Makefile
	@echo "Sending to linode VPS..."
	scp secret.tar.gz linode:~
	@echo "Cleaning up local archive..."
	rm secret.tar.gz
	@echo "Copy complete..."

.PHONY: help
help:
	@echo "Available targets:"
	@echo "  make        - Build release version (default)"
	@echo "  make dev    - Build debug version"
	@echo "  make asan   - Build with AddressSanitizer and UndefinedBehaviorSanitizer"
	@echo "  make clean  - Remove all build artifacts"
	@echo "  make deploy - Package and send to linode server"
	@echo "  make help   - Show this help message"

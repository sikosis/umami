CXX ?= c++
CPPFLAGS ?= -Isrc
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2
LDFLAGS ?=
PREFIX ?= $(HOME)/config/non-packaged
BINDIR ?= $(PREFIX)/bin

TARGET := build/umami
TEST_TARGET := build/umami_tests
COMMON_SOURCES := src/Logger.cpp src/PackageManager.cpp src/PantryPublisher.cpp src/ProcessRunner.cpp src/RepositoryPublisher.cpp
# Cookbook sources retained in the checkout during the transition.
# COMMON_SOURCES += src/Catalog.cpp src/CatalogRefresh.cpp src/InstalledState.cpp src/JsonSupport.cpp src/Paths.cpp src/RecipeManager.cpp
SOURCES := src/main.cpp $(COMMON_SOURCES)
OBJECTS := $(SOURCES:src/%.cpp=build/%.o)
TEST_OBJECTS := build/tests.o $(COMMON_SOURCES:src/%.cpp=build/%.o)

.PHONY: all clean install test

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $(OBJECTS)

$(TEST_TARGET): $(TEST_OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $(TEST_OBJECTS)

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

build/main.o: src/Version.h

build/tests.o: tests/tests.cpp
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: $(TARGET) $(TEST_TARGET)
	./$(TEST_TARGET)
	sh tests/pantry-publish.sh ./$(TARGET)
	sh tests/pantry-enable.sh ./$(TARGET)
	sh tests/install.sh

install: $(TARGET)
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 "$(TARGET)" "$(DESTDIR)$(BINDIR)/umami"

clean:
	rm -rf build

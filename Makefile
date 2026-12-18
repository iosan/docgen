# Shortcuts for common tasks. CMake does the actual work, see CMakeLists.txt.

JOBS ?= $(shell nproc)
ARGS ?=

# The tests open windows, so use a virtual display if there is no real one
ifeq ($(DISPLAY)$(WAYLAND_DISPLAY),)
XVFB := xvfb-run -a
endif

.DEFAULT_GOAL := build
.PHONY: help build run test coverage install-deps clean distclean

help: ## Show this list
	@awk -F ':.*## ' '/^[a-z-]+:.*## / { printf "  make %-14s %s\n", $$1, $$2 }' $(MAKEFILE_LIST)

build: ## Build DocGen (default)
	cmake -S . -B build
	cmake --build build -j $(JOBS)

run: build ## Build and start DocGen; name files with ARGS="a.txt b.txt"
	./build/docgen $(ARGS)

test: build ## Build and run the tests
	$(XVFB) ctest --test-dir build --output-on-failure -j 4

coverage: ## Run the tests and create a coverage report
	cmake -S . -B build/cov -DCMAKE_BUILD_TYPE=Coverage
	cmake --build build/cov -j $(JOBS)
	$(XVFB) cmake --build build/cov --target coverage

install-deps: ## Install the required packages (Ubuntu, uses sudo)
	./resources/install_deps.sh

clean: ## Delete compiled files
	if [ -f build/CMakeCache.txt ]; then cmake --build build --target clean; fi
	rm -rf build/cov

distclean: ## Delete the whole build folder
	rm -rf build

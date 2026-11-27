DUMMY_EXAMPLE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))

.PHONY: dummy_example-help dummy_example-build dummy_example-clean

dummy_example-help:
	@echo "dummy_example: disposable host-only package example"
	@echo "  dummy_example-build - configure and build the CMake example"

dummy_example-build:
	cmake -S "$(DUMMY_EXAMPLE_DIR)" -B "$(DUMMY_EXAMPLE_DIR)build"
	cmake --build "$(DUMMY_EXAMPLE_DIR)build"

dummy_example-clean:
	rm -rf "$(DUMMY_EXAMPLE_DIR)build"

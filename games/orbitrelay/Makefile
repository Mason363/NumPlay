PYTHON ?= python3
HOST_CC ?= cc
NWLINK ?= nwlink
TOOLCHAIN ?=
BUILD_DIR ?= output
.PHONY: build test clean
build:
	$(PYTHON) tools/build.py --nwlink "$(NWLINK)" --output "$(BUILD_DIR)" $(if $(TOOLCHAIN),--toolchain "$(TOOLCHAIN)")
test:
	$(PYTHON) tools/test.py --cc "$(HOST_CC)"
clean:
	$(PYTHON) -c "import shutil; shutil.rmtree('output', ignore_errors=True)"

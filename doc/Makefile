# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# Makefile for Sphinx documentation

# You can set these variables from the command line, and also
# from the environment for the first two.
SPHINXOPTS    ?=
SPHINXBUILD   ?= sphinx-build
SOURCEDIR     = .
BUILDDIR      = _build
ENVDIR        = .venv
PYTHON        = python3
ACTIVATE      = . $(ENVDIR)/bin/activate
DOXYFILES     =  Doxyfile.iio Doxyfile.target Doxyfile.bm Doxyfile.generic Doxyfile.zephyr Doxyfile.core Doxyfile.profiling
DOXYDIR       = _doxygen

# Put it first so that "make" without argument is like "make help".

all: Makefile venv system-deps
	@${MAKE} -s help


.PHONY: all doxygen html auto help clean clean-all Makefile system-deps component-docs

system-deps:
	@command -v doxygen >/dev/null 2>&1 || (echo "[Makefile] Installing doxygen..." && sudo apt-get update && sudo apt-get install -y doxygen)
	@command -v dot >/dev/null 2>&1 || (echo "[Makefile] Installing graphviz..." && sudo apt-get update && sudo apt-get install -y graphviz)

# Wrapper for Sphinx "make mode" option.
help clean: Makefile venv
	$(ACTIVATE); $(SPHINXBUILD) -M $@ "$(SOURCEDIR)" "$(BUILDDIR)" $(SPHINXOPTS)

# Run Doxygen to generate XML for each API group.
doxygen: Doxyfile.base $(DOXYFILES)
	@for f in $(DOXYFILES); do \
		dir=$(DOXYDIR)/$$(echo $$f | sed 's/Doxyfile\.//'); \
		mkdir -p $$dir; \
		echo "[Doxygen] $$f"; \
		doxygen $$f; \
	done

# Generate component catalog markdown from YAML descriptors.
component-docs: venv
	$(ACTIVATE); datax-rt component docs --output autogen/components ../lib/modules

html: Makefile venv system-deps doxygen component-docs
	$(ACTIVATE); $(SPHINXBUILD) -M $@ "$(SOURCEDIR)" "$(BUILDDIR)" $(SPHINXOPTS)

auto: Makefile venv system-deps doxygen component-docs
	$(ACTIVATE); sphinx-autobuild -b html -d "$(BUILDDIR)/doctrees" \
		$(foreach dir,$(wildcard ../packages),--watch "$(dir)") \
		--ignore "$(SOURCEDIR)/packages" --ignore "$(BUILDDIR)" \
		"$(SOURCEDIR)" "$(BUILDDIR)/html" $(SPHINXOPTS)

# Redirection so venv is only rebuilt when needed.
venv: $(ENVDIR)/sentinel

# Create a venv and install the requirements (datax-rt CLI is pulled in via
# requirements-doc.txt, which references ../cli).
$(ENVDIR)/sentinel: requirements-doc.txt
	test -d $(ENVDIR) || $(PYTHON) -m venv $(ENVDIR)
	$(ACTIVATE); pip install -Ur requirements-doc.txt
	touch $(ENVDIR)/sentinel

# Clean up all artifacts.
clean-all:
	rm -rf $(ENVDIR) $(BUILDDIR) $(DOXYDIR) autogen packages

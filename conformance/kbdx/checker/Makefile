ROOT_DIR := ../../..
DEPS_LOCAL := $(ROOT_DIR)/deps/local
SCHEME ?= $(DEPS_LOCAL)/bin/chibi-scheme
SCHEME_ENV ?= CHIBI_MODULE_PATH="../..:$(DEPS_LOCAL)/share/chibi:$(DEPS_LOCAL)/lib/chibi"
TESTS := event-test.scm binder-test.scm

.PHONY: test
test: $(TESTS)
	@for t in $(TESTS); do \
		echo "==> $$t"; \
		$(SCHEME_ENV) $(SCHEME) $$t; \
	done

.PHONY: clean
clean:
	@rm -f *.log

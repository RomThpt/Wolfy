HOST_SOURCES := $(wildcard tests/*.cpp)
HOST_FLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Werror -Ifirmware/Wolfy -UNDEBUG

.PHONY: check lint typecheck test
check: test

lint: typecheck
typecheck:
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(HOST_FLAGS) -fsyntax-only $(HOST_SOURCES)

test: lint
	@set -e; \
	work=$$(mktemp -d "$${TMPDIR:-/tmp}/wolfy.XXXXXXXX"); \
	trap 'rm -f "$$work/test"; rmdir "$$work"' EXIT; \
	for source in $(HOST_SOURCES); do \
		echo "Testing $$source"; \
		$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(HOST_FLAGS) "$$source" -o "$$work/test"; \
		"$$work/test"; \
	done

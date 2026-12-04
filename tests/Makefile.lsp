# Makefile for LSP-based tests
#
# Include this instead of Makefile.boilerplate for tests that use the LSP interface.
# Provides LSP-specific debug targets that handle stdin redirection from input.lsp

include $(dir $(lastword $(MAKEFILE_LIST)))/Makefile.boilerplate

# A failed lsp_driver.py must not leave an empty input.lsp behind, since it would then
# be newer than input.json and never be generated again
.DELETE_ON_ERROR:

# Platform detection
UNAME_S := $(shell uname -s)

# Extend NORMALIZE to split joined LSP frames and ensure trailing newline
# (LSP protocol has no trailing newline, so we always add one for readability)
ifeq ($(UNAME_S),Darwin)
# BSD sed's $G appends an empty line whether or not one is missing, so this only
# agrees with the Linux variant for raw LSP frames. Output ending in a newline gets
# an extra line on macOS; such a test should not normalize it
NORMALIZE += -e 's/\(.\)Content-Length/\1\nContent-Length/g' -e '$$G'
else
NORMALIZE += -e 's/\(.\)Content-Length/\1\nContent-Length/g' -e '$$a\'
endif

# Default breaking point
DEBUG_BREAK = lsp_server

# Debug target - starts c-xref with stdin from input.lsp, then attaches debugger
ifeq ($(UNAME_S),Darwin)
debug: input.lsp
	@$(COMMAND) -delay=1 < input.lsp & echo $$! > .c-xref.pid
	@lldb -p `cat .c-xref.pid` -o 'breakpoint set --name internalCheckFail' -o 'breakpoint set --name $(DEBUG_BREAK)' $(EXTRA_DEBUG) -o 'continue'
	@rm -f .c-xref.pid
else
debug: input.lsp
	@echo "Setting ptrace_scope to allow attach..."
	@echo 0 | sudo tee /proc/sys/kernel/yama/ptrace_scope > /dev/null
	@$(COMMAND) -delay=1 < input.lsp & echo $$! > .c-xref.pid
	@gdb -q -p `cat .c-xref.pid` -ex "break internalCheckFail" -ex "break $(DEBUG_BREAK)" $(EXTRA_DEBUG) -ex "continue"
	@rm -f .c-xref.pid
endif

# Variant with cgdb (Linux only)
cgdb: input.lsp
ifeq ($(UNAME_S),Linux)
	@echo "Setting ptrace_scope to allow attach..."
	@echo 0 | sudo tee /proc/sys/kernel/yama/ptrace_scope > /dev/null
endif
	@$(COMMAND) -delay=1 < input.lsp & echo $$! > .c-xref.pid
	@cgdb -q -p `cat .c-xref.pid` -ex "break internalCheckFail" -ex "break $(DEBUG_BREAK)" $(EXTRA_DEBUG) -ex "continue"
	@rm -f .c-xref.pid

# Quick crash dump for segfaults (non-interactive)
ifeq ($(UNAME_S),Darwin)
crash: input.lsp
	lldb -b -o "run" -o "bt" -o "frame variable" \
	-- $(COMMAND) < input.lsp
else
crash: input.lsp
	gdb -batch -ex "run" -ex "bt" -ex "info locals" \
	--args $(COMMAND) < input.lsp
endif

include ../Makefile.server

# Verifies that #pragma once is per file: a/config.h and b/config.h have the same
# name, and both have #pragma once. Each is included as "config.h", from the
# directory it is in. Both are different files, so both must be read.

$(TEST):
	@rm -rf output output.tmp server-buffer
	@$(SERVER_DRIVER) commands.input > /dev/null
	@../../utils/cxref_reader .c-xref/db | grep "from_" > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

include ../Makefile.server

# The compiler's standard include directories are discovered, so <stddef.h> is
# found and parsed. It lives in the compiler's own include directory, and
# `offsetof` and `size_t` are defined there in every C standard.
#
# Their positions are not asserted. They differ between machines and compiler
# versions; the names do not.

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer
	@$(SERVER_DRIVER) commands.input $(EXTRA) > /dev/null
	@../../utils/cxref_reader .c-xref/db | grep -xE 'offsetof|size_t' | LC_ALL=C sort > output
	$(VERIFY)

trace: EXTRA = --extra "-debug -log=trace"
trace: $(TEST)

GDB_COMMANDS =

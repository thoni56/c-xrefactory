PREPARE = prepare

include ../Makefile.server

# Scenario: the scan walks a listed directory with a config of its own
#
# Given a project whose root holds source.c
# And a config of its own in sub, beside sub/nested.c
# And a config that lists sub
# When the client opens the project and parses all
# Then the snapshot records source.c
# And sub/nested.c

$(TEST): .c-xrefrc
	@$(SERVER_DRIVER) commands.input > output.tmp
	@grep "$(CURDIR)/" .c-xref/db | grep -E "\\.c($$|[^-])" | sed -e 's+.*$(CURDIR)/++' -e 's+\.c.*+.c+' | LC_ALL=C sort > output
	$(VERIFY)

prepare:
	@rm -rf .c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

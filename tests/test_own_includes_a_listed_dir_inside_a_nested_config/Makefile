PREPARE = prepare

include ../Makefile.server

# Scenario: a listed directory inside a directory with a config of its own is own, for the scan and the membership
#
# Given a project whose root holds source.c
# And a config of its own in nested, beside nested/other.c
# And a config that lists nested/sub, which holds listed.c
# When the client opens the project, parses all and asks for the membership of nested/sub/listed.c
# Then the answer is own
# And the snapshot records source.c and nested/sub/listed.c, but not nested/other.c

$(TEST): .c-xrefrc
	@$(SERVER_DRIVER) commands.input > output.tmp
	@{ grep -o '<membership[^>]*>[a-z]*' output.tmp | sed -e 's/.*>/membership: /' ; \
	   grep "$(CURDIR)/" .c-xref/db | grep -E "\\.c($$|[^-])" | sed -e 's+.*$(CURDIR)/++' -e 's+\.c.*+.c+' | LC_ALL=C sort ; } > output
	$(VERIFY)

prepare:
	@rm -rf .c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

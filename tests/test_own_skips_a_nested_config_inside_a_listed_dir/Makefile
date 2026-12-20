include ../Makefile.server

# Scenario: a config of its own inside a listed directory prunes it, for the scan and the membership
#
# Given a project whose root holds source.c
# And a config that lists ../lib beside the root, which holds lib.c
# And a config of its own in lib/sub, beside lib/sub/inner.c
# When the client opens the project, parses all and asks for the membership of lib/sub/inner.c
# Then the answer is outside
# And the snapshot records project/source.c and lib/lib.c, but not lib/sub/inner.c

$(TEST):
	@rm -rf project/.c-xref
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@{ grep -o '<membership[^>]*>[a-z]*' output.tmp | sed -e 's/.*>/membership: /' ; \
	   grep "$(CURDIR)/" project/.c-xref/db | grep -E "\\.c($$|[^-])" | sed -e 's+.*$(CURDIR)/++' -e 's+\.c.*+.c+' | LC_ALL=C sort ; } > output
	$(VERIFY)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf project/.c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

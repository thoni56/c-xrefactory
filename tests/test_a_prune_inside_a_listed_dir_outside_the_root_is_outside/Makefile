include ../Makefile.server

# Scenario: a -prune relative to the config prunes inside a listed directory outside the root
#
# Given a project whose root holds source.c
# And a config that lists ../lib beside the root, and prunes ../lib/tests
# When the client opens the project from source.c
# And asks for the membership of lib/lib.c and of lib/tests/lib_tests.c
# Then lib.c is own, and lib_tests.c is outside

$(TEST):
	@rm -rf project/.c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf project/.c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

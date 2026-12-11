include ../Makefile.server

# Scenario: a file in a directory the config lists outside the root is the project's own
#
# Given a project whose root holds source.c
# And a config that lists ../lib beside the root
# When the client opens the project from source.c
# And asks for the membership of lib/lib.c
# Then the answer is own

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

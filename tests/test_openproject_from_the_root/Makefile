include ../Makefile.server

# Scenario: a project is opened from its root
#
# Given a project whose root holds its config and source.c
# When the client opens the project from the root
# Then the answer is the root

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

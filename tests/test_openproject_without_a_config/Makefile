include ../Makefile.server

# Scenario: a project is opened where no config is found
#
# Given a home directory holding an old .c-xrefrc, i.e. the test directory
# When the client opens the project at the home directory
# Then the answer is an error
# And the server goes on, so the project below can be opened

$(TEST):
	@rm -rf project/.c-xref
	@-HOME=$(CURDIR) $(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf project/.c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

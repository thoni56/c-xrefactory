include ../Makefile.server

# Scenario: the client sends a request before it opens the project
#
# Given a server that has no project open
# When the client pushes on a symbol
# Then the answer is an error
# And the server goes on, so the project can be opened and the push answered

$(TEST):
	@rm -rf .c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf .c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

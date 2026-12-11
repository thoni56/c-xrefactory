include ../Makefile.server

# Scenario: a file under the root is the project's own
#
# Given a project whose root holds source.c
# When the client opens the project from source.c
# And asks for the membership of source.c
# Then the answer is own

$(TEST): .c-xrefrc
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

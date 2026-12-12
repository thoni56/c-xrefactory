include ../Makefile.server

# Scenario: a file under a nested config is outside the project
#
# Given a project whose root holds source.c
# And a config of its own in sub
# When the client opens the project from source.c
# And asks for the membership of sub/nested.c
# Then the answer is outside

$(TEST): .c-xrefrc
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

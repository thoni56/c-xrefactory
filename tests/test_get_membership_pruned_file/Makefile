include ../Makefile.server

# Scenario: a file under a pruned directory is outside the project
#
# Given a project whose root holds source.c
# And a config that prunes sub
# When the client opens the project from source.c
# And asks for the membership of sub/pruned.c
# Then the answer is outside

$(TEST): .c-xrefrc
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

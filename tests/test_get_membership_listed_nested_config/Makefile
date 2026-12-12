include ../Makefile.server

# Scenario: a file under a listed directory with a config of its own is own
#
# Given a project whose root holds source.c
# And a config of its own in sub
# And a config that lists sub
# When the client opens the project from source.c
# And asks for the membership of sub/nested.c
# Then the answer is own

$(TEST): .c-xrefrc
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

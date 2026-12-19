include ../Makefile.server

# Scenario: a new file that is not saved yet is own
#
# Given a project whose root holds source.c
# And the editor has newbuffer.c open in the root, not saved, so it is not on disk
# When the client opens the project
# And asks for the membership of source.c and of newbuffer.c
# Then both answers are own

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

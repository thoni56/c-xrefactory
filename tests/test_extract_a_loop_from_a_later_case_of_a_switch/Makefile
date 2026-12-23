include ../Makefile.server

# Scenario: a loop in a later case of a switch is extracted
#
# Given answer() has a switch with case 0, and then case 1 with a while loop
# When the while loop is extracted
# Then the extraction dialog shows newFunction_(operation)

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS = -ex 'br areThereJumpsInOrOutOfBlock' -ex 'continue'

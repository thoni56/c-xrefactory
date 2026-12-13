include ../Makefile.server

# Scenario: completion in a loop whose third part has a _Generic
#
# Given source.c defines hasConfigFile()
# And a for loop whose third part assigns a _Generic
# And an if in the loop's body ends in the prefix hasCo
# When the client asks for completion at the end of the prefix
# Then the answer is hasConfigFile(
#
# glibc's C23 <string.h> makes strrchr() and its relatives such a _Generic.

$(TEST): .c-xrefrc
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

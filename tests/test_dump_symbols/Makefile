include ../Makefile.server

# Scenario: the dump names the symbols in the table
#
# Given source.c defines global and f, and f has a local variable local
# When the project is opened and source.c is parsed, by a push on local
# Then a dump of the symbols names f, global and local

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer .c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

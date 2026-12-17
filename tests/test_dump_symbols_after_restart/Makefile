include ../Makefile.server

# Scenario: the snapshot keeps the locals (ADR-0038)
#
# Given source.c defines global and f, and f has a local variable local
# And a first session parsed source.c, by a push on local, and wrote the snapshot at exit
# When a second session opens the project, which loads the snapshot and parses nothing
# Then a dump of the symbols names f, global and local

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer .c-xref
	@-$(SERVER_DRIVER) commands_session1.input $(EXTRA1) > session1.output 2>&1
	@-$(SERVER_DRIVER) commands_session2.input $(EXTRA2) > output.tmp 2>&1
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA1 = --extra '-debug -log=trace1'
trace: EXTRA2 = --extra '-debug -log=trace2'
trace: $(TEST)

GDB_COMMANDS =

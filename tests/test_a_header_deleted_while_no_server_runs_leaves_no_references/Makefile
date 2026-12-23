include ../Makefile.server

# Scenario: a header deleted while no server runs leaves no references behind
#
# Given definer.c and user.c both include header.h, which declares f
# And a session has pushed on f and exited, which saved the snapshot
# When header.h is deleted on disk
# And a second session pushes on f in definer.c
# Then no reference to f is in header.h

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer .c-xref
	@cp header.h.original header.h
	@-$(SERVER_DRIVER) commands_session1.input $(EXTRA1) > output.tmp 2>&1
	@rm header.h
	@-$(SERVER_DRIVER) commands_session2.input $(EXTRA2) >> output.tmp 2>&1
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA1 = --extra '-debug -log=trace1'
trace: EXTRA2 = --extra '-debug -log=trace2'
trace: $(TEST)

GDB_COMMANDS =

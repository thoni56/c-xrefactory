include ../Makefile.server

# A header is complete when its includers are built on each side of a restart
#
# Given a.c and b.c both include h.h, and the editor holds a.c
# When h.h gets a line at the top on disk, and a.c is saved
# And a push on the local s in a.c builds a.c alone, and the server exits
# And a second session pushes in b.c, which builds b.c alone
# Then f is listed only at its new line in h.h, not also at the old one

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer .c-xref log
	@cp h.h.original h.h
	@-$(SERVER_DRIVER) commands_session1.input $(EXTRA1) > output.tmp 2>&1
	@-$(SERVER_DRIVER) commands_session2.input $(EXTRA2) >> output.tmp 2>&1
	@{ $(BUILT_PER_REQUEST) ; $(NORMALIZE) output.tmp ; } > output
	$(VERIFY)

trace: EXTRA1 = --extra '-debug -log=trace1'
trace: EXTRA2 = --extra '-debug -log=trace2'
trace: $(TEST)

GDB_COMMANDS =

# A header is complete when its includers are built one request at a time
#
# Given a.c and b.c both include h.h, and the editor holds a.c with an unsaved local s
# When h.h gets a line at the top on disk, a push on s builds the held a.c alone,
#   and a push in b.c, with a.c still held, then builds only b.c
# Then f is listed only at its new line in h.h, not also at the old one

include ../Makefile.server

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer log
	@cp h.h.original h.h
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@{ $(BUILT_PER_REQUEST) ; $(NORMALIZE) output.tmp ; } > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

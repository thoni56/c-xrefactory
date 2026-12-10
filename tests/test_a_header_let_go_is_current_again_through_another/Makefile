# Scenario: a header let go is current again, although it is included through another
#
# Given a.c and b.c include outer.h, which includes inner.h
# And a push held inner.h with new content, so both were built from that
# When the next push no longer holds inner.h, which changes it, and builds both
# Then a third push finds nothing out of date

include ../Makefile.server

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer log
	@touch -t 200001010000 a.c b.c outer.h inner.h
	-@$(SERVER_DRIVER) commands.input $(EXTRA) > /dev/null
	@$(BUILT_PER_REQUEST) > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

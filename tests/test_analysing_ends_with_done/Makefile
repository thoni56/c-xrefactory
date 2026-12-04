include ../Makefile.server

# Scenario: the progress of an analysis ends with Done
#
# Given 3 CUs that, like main.c, include h.h, none of them parsed
# When shared is pushed on in main.c
# Then the last progress record says the analysis is done

SIBLINGS = 1 2 3

$(TEST): .c-xrefrc
	@rm -rf .c-xref sibling*.c
	@for n in $(SIBLINGS) ; do printf '#include "h.h"\nint s$$n(void) { return shared; }\n' > sibling$$n.c ; done
	@-$(SERVER_DRIVER) commands.input --show-progress --extra=-progress-unthrottled $(EXTRA) > output.tmp 2>&1
	@grep "<progress>" output.tmp | tail -1 > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

include ../Makefile.server

# Scenario: every sibling is analysed in one request, however many there are
#
# Given 130 CUs that, like main.c, include h.h, none of them parsed
# When shared is pushed on in main.c twice
# Then the first push builds main.c and all 130 siblings, and the second nothing

SIBLINGS = $(shell seq -w 1 130)

$(TEST): .c-xrefrc
	@rm -rf .c-xref sibling*.c log
	@for n in $(SIBLINGS) ; do printf '#include "h.h"\nint s$$n(void) { return shared; }\n' > sibling$$n.c ; done
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@$(BUILT_PER_REQUEST) > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

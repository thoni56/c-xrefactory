include ../Makefile.server

# Scenario: a search that carries -cancel does not analyse, and does not ask
#
# Given 130 CUs that, like main.c, include h.h, none of them parsed
# When a search is made from main.c, with -cancel in the same request
# Then it answers from what is analysed, without asking, and does not find the symbol
# in the last one
#
# A test can then rely on a "no" without answering a question.

SIBLINGS = $(shell seq -w 1 130)

$(TEST): .c-xrefrc
	@rm -rf .c-xref sibling*.c
	@for n in $(SIBLINGS) ; do printf '#include "h.h"\nint s%s(void) { return shared; }\n' $$n > sibling$$n.c ; done
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@$(NORMALIZE) output.tmp | grep -E "wait-confirmation|<error|FATAL|sibling130|symbol-list" > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

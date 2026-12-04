include ../Makefile.server

# Scenario: a search that carries -continue analyses without asking
#
# Given 130 CUs that, like main.c, include h.h, none of them parsed
# When a search is made from main.c, with -continue in the same request
# Then it analyses all of them without asking, and finds the symbol in the last one
#
# A script cannot know if the question comes, since that depends on the size of the
# project. With the answer in the request, it does not need to.

SIBLINGS = $(shell seq -w 1 130)

$(TEST): .c-xrefrc
	@rm -rf .c-xref sibling*.c
	@for n in $(SIBLINGS) ; do printf '#include "h.h"\nint s%s(void) { return shared; }\n' $$n > sibling$$n.c ; done
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@$(NORMALIZE) output.tmp | grep -E "wait-confirmation|<error|FATAL|sibling130" > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

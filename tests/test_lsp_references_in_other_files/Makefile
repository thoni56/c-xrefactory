# Scenario: the LSP server finds the references in files that nothing has parsed
#
# Given a project where other.c defines counter, and there is no snapshot
# And source.c uses counter, declared in counter.h
# When the client opens only source.c and asks for the references to counter
# Then the answer is the declaration in counter.h, the definition in other.c and the use in source.c

include ../Makefile.lsp


ARGUMENTS = -lsp

$(TEST): input.lsp
	$(COMMAND) > output.tmp < input.lsp
	$(NORMALIZE) output.tmp | tail -n +4 | grep -v Content-Length > output
	$(VERIFY)

trace: ARGUMENTS+=-debug -log=log
trace: $(TEST)

input.lsp: input.json
	../../utils/lsp_driver.py input.json --curdir=$(CURDIR) > input.lsp

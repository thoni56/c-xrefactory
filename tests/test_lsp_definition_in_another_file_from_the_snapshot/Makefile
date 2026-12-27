# Scenario: the LSP server finds a definition in another file from the snapshot
#
# Given a snapshot from a native server, where other.c defines counter
# And source.c uses counter, declared in counter.h
# When the client opens only source.c and asks for the definition of counter
# Then the answer is the definition in other.c, which the client never opened

include ../Makefile.lsp


ARGUMENTS = -lsp

$(TEST): input.lsp
	@$(SERVER_DRIVER) commands.input > /dev/null
	$(COMMAND) > output.tmp < input.lsp
	$(NORMALIZE) output.tmp | tail -n +4 | grep -v Content-Length > output
	$(VERIFY)

trace: ARGUMENTS+=-debug -log=log
trace: $(TEST)

input.lsp: input.json
	../../utils/lsp_driver.py input.json --curdir=$(CURDIR) > input.lsp

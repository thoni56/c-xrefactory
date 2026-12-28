# Scenario: the LSP server shows the progress of the build for a cold definition
#
# Given a project where other.c defines counter, and there is no snapshot
# And a client that can show progress
# When the client opens source.c and asks for the definition of counter
# Then the server creates a progress token, and begins, reports and ends the build
# And then answers with the definition in other.c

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

# Scenario: a file without a .c-xrefrc gets no project
#
# Given a file with no .c-xrefrc above it
# When the client opens it and asks for a definition in it
# Then the server shows an error message
# And the file is not parsed, so there is no definition
#
# The boilerplate generates a .c-xrefrc here, so the test removes it.

include ../Makefile.lsp


ARGUMENTS = -lsp

$(TEST): input.lsp
	@rm -f .c-xrefrc
	$(COMMAND) > output.tmp < input.lsp
	$(NORMALIZE) output.tmp | tail -n +4 | grep -v Content-Length > output
	$(VERIFY)

trace: ARGUMENTS+=-debug -log=log
trace: $(TEST)

input.lsp: input.json
	../../utils/lsp_driver.py input.json --curdir=$(CURDIR) > input.lsp

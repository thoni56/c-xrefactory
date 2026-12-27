# Scenario: a definition request with the cursor inside an identifier
#
# Given source.c, where main() calls myFunction() on line 6
# When the client asks for the definition with the cursor at the "n" of "myFunction"
# Then the answer is the definition of myFunction() on line 1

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

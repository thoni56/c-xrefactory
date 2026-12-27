# Scenario: the LSP server finds a definition from the C code in a Yacc action
#
# Given file.y, whose action calls func, declared in file2.h
# And file2.c, which includes file2.h and defines func
# When the client opens only file.y and asks for the definition of func
# Then the answer is the definition in file2.c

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

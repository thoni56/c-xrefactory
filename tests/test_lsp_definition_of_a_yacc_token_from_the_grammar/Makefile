# Scenario: the LSP server finds both definitions of a Yacc token, from the grammar
#
# Given grammar.y, with %token NUMBER and the rule expr: NUMBER
# And grammar.tab.h, the header Bison generates, with NUMBER in enum yytokentype
# And lexer.c, which includes grammar.tab.h and returns NUMBER
# When the client opens only grammar.y and asks for the definition of NUMBER
# Then the answer is the %token in grammar.y and the enum constant in grammar.tab.h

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

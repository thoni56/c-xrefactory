# Scenario: the LSP server finds the definition of a nonterminal in a grammar
#
# Given grammar.y, with %token NUMBER, and the rules expr: term and term: NUMBER
# When the client asks for the definition of the nonterminal in a rule
# Then the answer is the rule of term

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

include ../Makefile.server

# Scenario: Inline Variable reads an initializer with a bracket in a string
#
# Given n is initialized to a call with ")" as its argument
# When n is inlined, with the cursor on its declaration
# Then the use gets the whole call, without parentheses,
#   and the declaration is removed

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

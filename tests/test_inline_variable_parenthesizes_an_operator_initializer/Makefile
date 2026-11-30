include ../Makefile.server

# Scenario: Inline Variable puts parentheses around an initializer with an operator
#
# Given sum is initialized to a + b, and used in 2 * sum
# When sum is inlined, with the cursor on its declaration
# Then the use becomes 2 * (a + b), not 2 * a + b

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

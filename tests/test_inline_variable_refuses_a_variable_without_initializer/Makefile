include ../Makefile.server

# Scenario: Inline Variable refuses a variable without an initializer
#
# Given n is declared without an initializer
# When n is inlined, with the cursor on its declaration
# Then it is refused, since there is nothing to put in its place,
#   and nothing is changed

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

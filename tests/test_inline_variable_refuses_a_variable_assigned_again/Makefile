include ../Makefile.server

# Scenario: Inline Variable refuses a variable that is assigned again
#
# Given ok is declared with an initializer, and assigned again in an if
# When ok is inlined, with the cursor on its declaration
# Then it is refused, since a use after the assignment would get the wrong value,
#   and nothing is changed

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

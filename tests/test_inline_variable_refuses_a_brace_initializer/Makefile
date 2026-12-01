include ../Makefile.server

# Scenario: Inline Variable refuses a brace initializer
#
# Given values is an array initialized with {1, 2}
# When values is inlined, with the cursor on its declaration
# Then it is refused, since {1, 2} is not an expression a use can take,
#   and nothing is changed

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

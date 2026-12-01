include ../Makefile.server

# Scenario: Inline Variable puts parentheses around a cast
#
# Given bytes is initialized to (char *)p, and used in bytes[1]
# When bytes is inlined, with the cursor on its declaration
# Then the use becomes ((char *)p)[1], since (char *)p[1] indexes before it casts

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

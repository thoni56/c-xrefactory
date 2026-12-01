include ../Makefile.server

# Scenario: Inline Variable refuses a call initializer that is used twice
#
# Given n is initialized with a call to next(), and used twice
# When n is inlined, with the cursor on its declaration
# Then it is refused, since next() would be called twice,
#   and nothing is changed

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

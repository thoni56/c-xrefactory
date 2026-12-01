include ../Makefile.server

# Scenario: Inline Variable refuses a declaration of several variables
#
# Given w is declared together with d, in one declaration
# When w is inlined, with the cursor on its declaration
# Then it is refused, since removing the line would also remove d,
#   and nothing is changed

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

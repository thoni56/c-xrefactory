include ../Makefile.server

# Scenario: inline a local that is only returned
#
# Given okToAnalyse() assigns ok once and returns it, as after an Extract Function
# When ok is inlined, with the cursor on its declaration
# Then the return gets the initializer, and the declaration line goes

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

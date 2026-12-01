include ../Makefile.server

# Scenario: Inline Variable removes a declaration that goes over several lines
#
# Given sum is initialized to a call whose arguments go over two lines
# When sum is inlined, with the cursor on its declaration
# Then the use gets the whole call, and both lines of the declaration go

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

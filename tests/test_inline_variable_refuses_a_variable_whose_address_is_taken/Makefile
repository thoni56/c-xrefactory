include ../Makefile.server

# Scenario: Inline Variable refuses a variable whose address is taken
#
# Given ok is declared with an initializer, and its address is passed to adjust()
# When ok is inlined, with the cursor on its declaration
# Then it is refused, since adjust() can change it, and nothing is changed

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

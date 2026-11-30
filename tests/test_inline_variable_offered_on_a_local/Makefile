include ../Makefile.server

# Scenario: Inline Variable is offered on a local
#
# Given okToAnalyse() declares the local ok
# When the available refactorings are asked for with the cursor on ok
# Then Inline Variable is among them

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

include ../Makefile.server

# Scenario: a push on a CU that is current answers from the table
#
# Given source.c is built by a first push on i
# When i is pushed on again, with nothing changed
# Then the second push goes to the definition of i without parsing source.c,
# so there is no <analysing> record for it

$(TEST):
	@rm -rf .c-xref output output.tmp server-buffer run.stdout run.stderr
	-@$(SERVER_DRIVER) commands.input $(EXTRA) > run.stdout 2> run.stderr
	@(grep -o -E "<analysing [^>]*>[^<]*source.c|<position-lc [^>]*>[^<]*" run.stdout; true) \
	    | $(NORMALIZE) > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

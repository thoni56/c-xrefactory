include ../Makefile.server

# Scenario: the build of the request CU reports its messages, as its parse does
#
# Given a push on i has parsed source.c
# When source.c is edited and a next is done in it
# Then the next builds source.c, and announces it with an <analysing> record

$(TEST):
	@rm -rf .c-xref output output.tmp server-buffer run.stdout run.stderr
	-@$(SERVER_DRIVER) commands.input $(EXTRA) > run.stdout 2> run.stderr
	@(grep -o -E "<analysing [^>]*>[^<]*source.c" run.stdout; true) \
	    | $(NORMALIZE) > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

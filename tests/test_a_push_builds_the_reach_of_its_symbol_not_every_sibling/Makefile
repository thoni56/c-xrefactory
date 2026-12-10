include ../Makefile.server

# Scenario: a push builds the reach of its symbol, not every sibling
#
# Given main.c includes used.h, which declares used, and other.h
# And reacher.c includes used.h and defines used, and sibling.c includes only other.h
# And nothing is parsed
# When used is pushed on in main.c
# Then main.c and reacher.c are built, not sibling.c
# And the push goes to the definition of used in reacher.c

$(TEST): .c-xrefrc
	@rm -rf .c-xref output output.tmp server-buffer log
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@{ $(BUILT_PER_REQUEST) ; grep -o "<position-lc [^>]*>[^<]*" output.tmp | $(NORMALIZE) ; } > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

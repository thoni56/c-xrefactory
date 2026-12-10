include ../Makefile.server

# Scenario: a push on a macro builds the CUs that reach its #define
#
# Given config.h defines LIMIT, and a.c and b.c include it
# And a.c also includes other.h, which c.c includes too
# And nothing is parsed
# When LIMIT is pushed on in a.c
# Then a.c and b.c are built, not c.c, which shares only other.h with a.c
# And the push goes to the #define of LIMIT

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer log .c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@{ $(BUILT_PER_REQUEST) ; grep -o "<position-lc [^>]*>[^<]*" output.tmp | $(NORMALIZE) ; } > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

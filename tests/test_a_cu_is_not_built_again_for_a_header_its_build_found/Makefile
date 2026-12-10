include ../Makefile.server

# Scenario: a CU is not built again for a header that its own build found
#
# Given a.c and b.c both include h.h, and a.c also includes p.h as <p.h>, which the scan
#   does not follow
# When shared is pushed on in b.c, which builds a.c, whose parse reads p.h
# And shared is pushed on again, with nothing changed in between
# Then the first push builds b.c and a.c, and the second builds nothing, since p.h is what
#   the build read

$(TEST): .c-xrefrc
	@rm -rf .c-xref log
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@$(BUILT_PER_REQUEST) > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

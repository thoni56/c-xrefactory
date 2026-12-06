include ../Makefile.server

# Scenario: a parse-all request parses every compilation unit, without asking
#
# Given 130 CUs that do not include each other, none of them parsed
# When the project is parsed with -parse-all
# Then all 130 are parsed, and the server asked nothing, although 130 is above the
# number it otherwise asks about

UNITS = $(shell seq -w 1 130)

$(TEST): .c-xrefrc
	@rm -rf .c-xref unit*.c
	@for n in $(UNITS) ; do printf 'int f%s(void) { return 1; }\n' $$n > unit$$n.c ; done
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@echo "asked: $$(grep -c '<ask-confirmation' output.tmp)" > output
	@echo "parsed: $$(../../utils/cxref_reader .c-xref/db | grep -cxE 'f[0-9]+')" >> output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

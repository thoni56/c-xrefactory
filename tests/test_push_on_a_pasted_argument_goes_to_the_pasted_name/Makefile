include ../Makefile.server

# Scenario: a push on a pasted argument goes to the pasted name
#
# Given MACRO(x, y) pastes its arguments, and ac is declared
# And MACRO(a, c) makes ac, which also gives the collation item a##c at the c
# When the c in MACRO(a, c) is pushed
# Then the push goes to the declaration of ac, and a##c does not make it a menu

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer .c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

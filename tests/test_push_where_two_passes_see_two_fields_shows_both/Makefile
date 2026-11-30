include ../Makefile.server

# Scenario: a push where two passes see two different fields shows both
#
# Given pass 1 defines S as struct a and pass 2 as struct b, both with a field x
# When the x in p->x is pushed
# Then the browser shows a.x and b.x, both selected

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer .c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp 2>&1
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

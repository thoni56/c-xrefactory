include ../Makefile.server

# Verifies that Rename Macro reaches an #ifdef that reads the macro before it is
# defined. FEATURE is undefined at the #ifdef on line 1, and defined on line 5.
# An include guard is the common case: its #ifndef reads the macro just before
# the #define.

$(TEST):
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

include ../Makefile.server

# Verifies that a header that only looks guarded is read again, each with PART=1 and
# then PART=2:
#   after.h  - a declaration after the #endif: after_1 and after_2
#   before.h - a declaration before the #ifndef: before_1 and before_2
#   else.h   - an #else at the top level: only else_2
#   undef.h  - guarded, but source.c #undefs its macro in between: undef_1 and undef_2
#   guard.h  - a real guard: only guard_1

$(TEST):
	@rm -rf output output.tmp server-buffer
	@$(SERVER_DRIVER) commands.input > /dev/null
	@../../utils/cxref_reader .c-xref/db | grep -E '^(after|before|else|undef|guard)_[0-9]' | sort > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

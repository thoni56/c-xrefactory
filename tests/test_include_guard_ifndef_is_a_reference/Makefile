include ../Makefile.server

# Verifies that an include guard's #ifndef is a reference of its macro, also when no
# CU includes the header twice. At the first include the macro is still undefined
# there, so the reference is made when the guard is recognized, at the end of the file.
# Without it, Rename of FOO_H would leave the #ifndef behind and break the guard.

$(TEST):
	@rm -rf output output.tmp server-buffer
	@$(SERVER_DRIVER) commands.input > /dev/null
	@../../utils/cxref_reader -v .c-xref/db | grep -A2 '^FOO_H' > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

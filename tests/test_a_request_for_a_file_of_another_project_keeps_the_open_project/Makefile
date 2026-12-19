include ../Makefile.server

# A request for a file of another project keeps the open project
#
# Given dir_a and dir_b each have their own .c-xrefrc
# And the server has opened the project from dir_a/source.c
# When a push is done in dir_b/source.c
# Then the snapshot is written in dir_a, and dir_b gets none

$(TEST):
	@rm -rf dir_a/.c-xref dir_b/.c-xref output output.tmp server-buffer
	@$(SERVER_DRIVER) commands.input > /dev/null
	@ls dir*/.c-xref/db > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

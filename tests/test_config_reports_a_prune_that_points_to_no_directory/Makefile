include ../Makefile.server

# Given a .c-xrefrc with a -prune of a directory that does not exist
# When the server loads it
# Then the -prune reaches the client as a <log> at the position of its path.
# A cold start loads the config twice, hence the two pairs.

$(TEST):
	@rm -rf output output.tmp server-buffer run.stdout run.stderr
	-@$(SERVER_DRIVER) commands.input > run.stdout 2> run.stderr
	@(grep -oE "<(analysing|log) [^>]*>[^<]*c-xrefrc[^<]*" run.stdout; true) \
	    | $(NORMALIZE) > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

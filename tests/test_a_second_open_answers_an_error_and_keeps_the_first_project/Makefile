include ../Makefile.server

# Scenario: the client opens a second project on a server that has one open
#
# Given dir_a and dir_b each have their own .c-xrefrc
# And the server has opened dir_a
# When the client opens dir_b
# Then the answer is an error that names dir_a
# And dir_a stays open, so a file in dir_b is outside

$(TEST):
	@rm -rf dir_a/.c-xref dir_b/.c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf dir_a/.c-xref dir_b/.c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

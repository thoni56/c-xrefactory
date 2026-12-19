include ../Makefile.server

# Scenario: a sibling whose path starts with the root's is outside the project
#
# Given project_a with a config, and project_ab beside it
# When the client opens project_a
# And asks for the membership of project_ab/source.c, whose path starts with project_a's
# Then the answer is outside

$(TEST):
	@rm -rf project_a/.c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	@$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf project_a/.c-xref

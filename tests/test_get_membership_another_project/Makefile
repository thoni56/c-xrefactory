include ../Makefile.server

# Scenario: a file of another project is outside the project
#
# Given project_a and project_b side by side, each with a config of its own
# When the client opens project_a
# And asks for the membership of project_b/source.c
# Then the answer is outside

$(TEST):
	@rm -rf project_a/.c-xref project_b/.c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	@$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf project_a/.c-xref project_b/.c-xref

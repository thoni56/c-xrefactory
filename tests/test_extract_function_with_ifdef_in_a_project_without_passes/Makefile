include ../Makefile.server

# Scenario: Extract Function in a function with an #ifdef, in a project without passes
#
# Given the project config has no passes
# And the function around the region contains an #ifdef
# When the region is extracted to a function
# Then Extract extracts it, since there is only one way to see the function

$(TEST): .c-xrefrc
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

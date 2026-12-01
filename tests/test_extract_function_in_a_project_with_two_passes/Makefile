include ../Makefile.server

# Scenario: Extract Function in a project with two passes
#
# Given the project config has -pass1 and -pass2
# When a region is extracted to a function
# Then there is one extraction dialog, not one for each pass

$(TEST): .c-xrefrc
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

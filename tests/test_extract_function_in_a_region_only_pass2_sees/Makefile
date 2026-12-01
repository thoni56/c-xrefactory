include ../Makefile.server

# Scenario: Extract Function in a region that only the second pass sees
#
# Given the project config has -pass1 -DPASS1 and -pass2 -DPASS2
# And the region is inside #ifdef PASS2
# When the region is extracted to a function
# Then the extraction is the one a project with PASS2 always defined gives

$(TEST): .c-xrefrc
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

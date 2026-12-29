include ../Makefile.server

# Scenario: a local declared in the extracted region and used after it
#
# Given a region that declares doubled
# And code after the region that uses doubled
# When the region is extracted as a macro
# Then the extraction is refused, since the macro cannot declare doubled for the code after it

$(TEST):
	@$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

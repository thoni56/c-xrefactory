include ../Makefile.server

# Scenario: a file outside the root is outside the project
#
# Given a project whose root holds source.c
# And other.c in a directory beside the root
# When the client opens the project from source.c
# And asks for the membership of other.c
# Then the answer is outside

# Override: place .c-xrefrc in project/ for auto-detect, not in test root
project/.c-xrefrc:
	@echo "[$(CURDIR)/project]" > $@
	@echo "  $(CURDIR)/project" >> $@

$(TEST): project/.c-xrefrc
	@rm -rf project/.c-xref
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

clean: clean-project-config
clean-project-config:
	@-rm -rf project/.c-xrefrc project/.c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

include ../Makefile.server

# Scenario: a header that an own file includes is visible
#
# Given a project whose root holds source.c
# And source.c includes external.h from an -I directory beside the root
# When the client opens the project
# And asks for the membership of external.h
# Then the answer is visible

# Override: place .c-xrefrc in project/ for auto-detect, not in test root
project/.c-xrefrc:
	@echo "[$(CURDIR)/project]" > $@
	@echo "  $(CURDIR)/project" >> $@
	@echo "  -I $(CURDIR)/external" >> $@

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

include ../Makefile.server

# Scenario: a push on a local after a restart
#
# Given source.c declares local in f()
# And a first session pushes on local and exits, which saves the snapshot without locals
# When a second session, where nothing has changed, pushes on local again
# Then both pushes go to the declaration of local, on line 4

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer .c-xref
	@touch -t 200001010000 source.c
	@-$(SERVER_DRIVER) commands_session1.input $(EXTRA1) > output.tmp 2>&1
	@-$(SERVER_DRIVER) commands_session2.input $(EXTRA2) >> output.tmp 2>&1
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA1 = --extra '-debug -log=trace1'
trace: EXTRA2 = --extra '-debug -log=trace2'
trace: $(TEST)

GDB_COMMANDS =

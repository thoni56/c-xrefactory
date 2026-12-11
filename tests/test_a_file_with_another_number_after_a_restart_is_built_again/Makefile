include ../Makefile.server

# Scenario: a file that the load gives another number is built again (ADR-0038)
#
# Given first.c, and a colliding file whose path takes the same slot in the file table
#   (colliding-name.py finds its name for this directory)
# And a first session asks in first.c, so first.c gets the slot and the colliding file
#   the next one, and builds both, and exits, which saves the snapshot
# When a second session asks in the colliding file, which comes into the file table
#   before the snapshot is loaded, so it takes the slot and first.c the next one
# Then both files have another number than in the snapshot, so both have changed,
#   and the second session builds both again, although nothing in them changed

$(TEST): .c-xrefrc
	@rm -rf .c-xref log log1 output output.tmp server-buffer colliding*.c
	@COLLIDING=$$(./colliding-name.py $(CURDIR)) ; \
	echo 'int colliding(void) { return 2; }' > $$COLLIDING ; \
	sed -e "s/COLLIDING/$$COLLIDING/g" commands_session2.template > commands_session2.input ; \
	$(SERVER_DRIVER) commands_session1.input $(EXTRA1) > output.tmp 2>&1 ; \
	$(SERVER_DRIVER) commands_session2.input $(EXTRA2) >> output.tmp 2>&1 ; \
	$(BUILT_PER_REQUEST) | sed -e "s/$$COLLIDING/colliding.c/" > output
	$(VERIFY)

trace: EXTRA1 = --extra '-debug -log=trace1'
trace: EXTRA2 = --extra '-debug -log=trace2'
trace: $(TEST)

GDB_COMMANDS =

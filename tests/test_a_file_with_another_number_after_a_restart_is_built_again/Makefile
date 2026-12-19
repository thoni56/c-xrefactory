include ../Makefile.server

# Scenario: a file that the load gives another number is built again (ADR-0038)
#
# Given first.c, and a colliding file whose path takes the same slot in the file table
#   (colliding-name.py finds its name for this directory)
# And a first session builds first.c, so first.c gets the slot
# And first.c is removed and the colliding file created, so a build marks first.c
#   deleted, which keeps its slot, and the colliding file gets the next one
# And the session exits, which saves a snapshot without first.c
# When a second session loads the snapshot, the colliding file gets the free slot
# Then the colliding file has another number than in the snapshot, so it has changed,
#   and the second session builds it again, although nothing in it changed

$(TEST): .c-xrefrc
	@rm -rf .c-xref log log1 output output.tmp server-buffer colliding*.c
	@cp first.c.original first.c
	@COLLIDING=$$(./colliding-name.py $(CURDIR)) ; \
	sed -e "s/COLLIDING/$$COLLIDING/g" commands_session1.template > commands_session1.input ; \
	sed -e "s/COLLIDING/$$COLLIDING/g" commands_session2.template > commands_session2.input ; \
	$(SERVER_DRIVER) commands_session1.input $(EXTRA1) > output.tmp 2>&1 ; \
	$(SERVER_DRIVER) commands_session2.input $(EXTRA2) >> output.tmp 2>&1 ; \
	$(BUILT_PER_REQUEST) | sed -e "s/$$COLLIDING/colliding.c/" > output
	$(VERIFY)

trace: EXTRA1 = --extra '-debug -log=trace1'
trace: EXTRA2 = --extra '-debug -log=trace2'
trace: $(TEST)

GDB_COMMANDS =

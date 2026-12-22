include ../Makefile.server

# Scenario: a relative -I in the config resolves against the config's directory, also in the scan
#
# Given a project in project/, whose config says -I../include
# And include/h.h beside the project, and project/source.c includes "h.h"
# And the server runs in the directory above the project, where ../include does not exist
# When the client opens the project and asks for the membership of include/h.h
# Then the answer is visible, since the scan found that source.c includes it

$(TEST):
	@rm -rf project/.c-xref output output.tmp server-buffer run.stdout run.stderr
	-@$(SERVER_DRIVER) commands.input $(EXTRA) > run.stdout 2> run.stderr
	@(grep -o '<membership[^>]*>[a-z]*' run.stdout | sed -e 's/.*>/membership: /'; true) > output
	$(VERIFY)

clean: clean-project-snapshot
clean-project-snapshot:
	@-rm -rf project/.c-xref

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

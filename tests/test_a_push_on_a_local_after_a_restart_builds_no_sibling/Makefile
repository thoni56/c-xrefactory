include ../Makefile.server

# Scenario: a push on a local after a restart builds no sibling
#
# Given main.c and sibling.c include shared.h, and a first session has built both and
#   saved them, which saves no locals
# And sibling.c has changed since, while main.c has not
# When a second session pushes on a local in main.c
# Then nothing is built, since only main.c has the local
# And the push goes to the declaration of the local

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer log .c-xref
	@cp sibling.c.v1 sibling.c
	@touch -t 200001010000 shared.h main.c sibling.c
	@-$(SERVER_DRIVER) commands_session1.input $(EXTRA) > output.tmp 2>&1
	@cp sibling.c.changed sibling.c
	@touch -t 200001020000 sibling.c
	@-$(SERVER_DRIVER) commands_session2.input $(EXTRA) >> output.tmp 2>&1
	@{ $(BUILT_PER_REQUEST) ; grep -o "<position-lc [^>]*>[^<]*" output.tmp | tail -1 | $(NORMALIZE) ; } > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

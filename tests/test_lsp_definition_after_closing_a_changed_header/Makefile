# Scenario: a closed document is read from the disk again
#
# Given a.h on disk defines struct point on its first line
# And the client opens a.h with two lines more before it, and opens a.c
# When the client asks for the definition of point in a.c
# Then the answer is line 3 of the opened a.h
# When the client closes a.h, without saving it
# And asks for the definition of point in a.c again
# Then the answer is the first line, as on disk

include ../Makefile.lsp


ARGUMENTS = -lsp

$(TEST): input.lsp
	$(COMMAND) > output.tmp < input.lsp
	$(NORMALIZE) output.tmp | tail -n +4 | grep -v Content-Length > output
	$(VERIFY)

trace: ARGUMENTS+=-debug -log=log
trace: $(TEST)

input.lsp: input.json
	../../utils/lsp_driver.py input.json --curdir=$(CURDIR) > input.lsp

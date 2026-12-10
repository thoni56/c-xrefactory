include ../Makefile.server

# Scenario: Extract Function writes a head longer than the column limit
#
# Given caller() has three locals with long names, used in one statement
# When that statement is extracted
# Then the new head, with three parameters, is written as the server sends it

$(TEST): .c-xrefrc
	@rm -rf .c-xref output output.tmp server-buffer
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@sed -n '/<extraction-dialog/,/<\/extraction-dialog>/p' output.tmp | $(NORMALIZE) > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

include ../Makefile.server

# Scenario: a syntax error in a for header keeps the references after it
#
# Given first() has a local dir, and a for whose third part is half-written
# And second() declares a dir of its own in its for
# When the client pushes the local dir and steps through its references
# Then they are the ones in first(), and none in second()

$(TEST): .c-xrefrc
	@rm -rf output output.tmp server-buffer
	@-$(SERVER_DRIVER) commands.input $(EXTRA) > output.tmp
	@grep -o 'line=[0-9]* col=[0-9]*' output.tmp | awk '!seen[$$0]++' > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

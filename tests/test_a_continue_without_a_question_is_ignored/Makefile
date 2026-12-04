include ../Makefile.server

# Scenario: a -continue that answers no question is ignored
#
# Given a search in a project under the limit for asking, so no question was asked
# When the client sends -continue
# Then the server answers nothing, and logs a warning
# And it answers the next request as usual
#
# A -continue in a request is the answer to a question the request may raise.
# Sent alone, the request has an answer but no operation. The client and the
# server are out of sync, and the user cannot act on that.

$(TEST):
	@rm -rf output output.tmp server-buffer
	@-$(SERVER_DRIVER) $(EXTRA) commands.input > output.tmp 2>&1
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

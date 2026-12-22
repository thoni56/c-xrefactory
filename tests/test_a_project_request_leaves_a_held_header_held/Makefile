include ../Makefile.server

# Scenario: a project request leaves a held header held
#
# Given a.c and b.c both include h.h, and h.h is held in an editor with edited content
# And shared has been pushed on in b.c, so a.c and b.c are built
# When a -get-membership is asked, without the preload
# And shared is pushed on in b.c again, with the same preload
# Then the second push analyses nothing

$(TEST): .c-xrefrc
	@rm -rf .c-xref
	@-$(SERVER_DRIVER) commands.input --show-progress --extra=-progress-unthrottled $(EXTRA) > output.tmp 2>&1
	@grep -E "^-browse-push|^-get-membership|<membership|<progress>" output.tmp | sed -e "s+$(CURDIR)+CURDIR+g" -e "s/ len=[0-9]*/ len=<n>/g" | awk '/<progress>/ { if (!inProgress) print; inProgress = 1; next } { inProgress = 0; print }' > output
	$(VERIFY)

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

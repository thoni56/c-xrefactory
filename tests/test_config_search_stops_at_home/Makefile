include ../Makefile.server

# Scenario: the search for a .c-xrefrc stops at the home directory
#
# A .c-xrefrc in the home directory is an old user-central config, not a project
# (doc/c-xrefrc.man). Each run asks for the project of a file below a home
# directory that holds one, and expects no project. The last run is a file in a
# project of its own below the home directory, which is found.
#
# HOME and the file's path can name the home directory differently, so the stop
# must recognise the directory, not its name.

HOMEDIR = $(CURDIR)/home
LINK = $(CURDIR)/home-link

# $(call ask,title,HOME,directory of source.c)
ask = echo "== $(1)" >> output.tmp ; \
	HOME='$(2)' $(SERVER_DRIVER) commands.input --curdir='$(3)' $(EXTRA) >> output.tmp

$(TEST): fixture
	@rm -f output.tmp
	@$(call ask,HOME is the home directory,$(HOMEDIR),$(HOMEDIR)/project)
	@$(call ask,the file is in the home directory,$(HOMEDIR),$(HOMEDIR))
	@$(call ask,HOME is a link to the home directory,$(LINK),$(HOMEDIR)/project)
	@$(call ask,the file is reached through a link to the home directory,$(HOMEDIR),$(LINK)/project)
	@$(call ask,HOME ends in a slash,$(HOMEDIR)/,$(HOMEDIR)/project)
	@$(call ask,a project below the home directory is found,$(HOMEDIR),$(HOMEDIR)/own)
	@$(NORMALIZE) output.tmp > output
	$(VERIFY)

fixture:
	@rm -rf home home-link
	@mkdir -p home/project home/own
	@echo '[/elsewhere]' > home/.c-xrefrc
	@touch home/source.c home/project/source.c home/own/source.c home/own/.c-xrefrc
	@ln -s home home-link

trace: EXTRA = --extra '-debug -log=trace'
trace: $(TEST)

GDB_COMMANDS =

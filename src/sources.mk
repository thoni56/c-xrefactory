MODULES = browsingmenu c_parser.tab cppexp_parser.tab characterreader commandlogger	\
commons complete contenttoken counters cpp_conditionals cxfile cxref dump editor editorbuffer editorbuffertable	\
editormarker encoding extract filedescriptor fileio filetable freshness globals hash id	\
includegraph init lexemstream json_utils lexem lexembuffer lexer log lsp lsp_adapter	\
lsp_dispatcher lsp_handler lsp_progress lsp_utils lsp_sender macroargumenttable main match memory	\
misc navigation options move_function optionsets organize_includes parsing parsers	\
position ppc progress projectstructure protocol rebuild refactorings refactory		\
reference referenceableitem referenceableitemtable search semact server session		\
stackmemory startup storage stringlist symbol symboltable timestamp type typemodifier	\
undo usage yacc_parser.tab yylex

modules:
	@echo MODULES=$(MODULES)
	@echo SRCS=$(SRCS)
	@echo OBJS=$(OBJS)

OBJDIR = .objects

CJSON_SRC := $(PPP_DIR)/cJSON/cJSON.c
CJSON_OBJ := $(OBJDIR)/cJSON.o
CJSON_DEP := $(OBJDIR)/cJSON.d

# cJSON is third-party code, and it passes an unsigned char ** as a char ** to strtod()
$(CJSON_OBJ): $(CJSON_SRC) | $(OBJDIR)
	$(CC) $(CFLAGS) -Wno-strict-aliasing -MMD -MP -c $< -o $@

SRCS = ${MODULES:=.c}
OBJS = $(addprefix $(OBJDIR)/,${SRCS:.c=.o}) $(CJSON_OBJ)
DEPS = $(addprefix $(OBJDIR)/,${SRCS:.c=.d}) $(CJSON_DEP)

$(OBJDIR)/%.o: %.c | $(OBJDIR)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(OBJDIR):
	-mkdir $(OBJDIR)

-include $(wildcard $(OBJDIR)/*.d)

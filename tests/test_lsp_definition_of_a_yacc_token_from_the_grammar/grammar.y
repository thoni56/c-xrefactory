%{
int yylex(void);
void yyerror(const char *message);
%}
%token NUMBER
%%
expr: NUMBER
;
%%

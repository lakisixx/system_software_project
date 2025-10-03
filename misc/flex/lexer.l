%{
#include "parser.tab.h"
#include <string.h>
#include <stdlib.h>
#include "../../inc/assembler.hpp"

extern Assembler assembler;
%}

%%

[ \t\r]+                ;
\n                      { return EOL; }
\#.*                    ;
;.*                     ;

"\.global"              { return T_GLOBAL; }
"\.extern"              { return T_EXTERN; }
"\.section"             { return T_SECTION; }
"\.word"                { return T_WORD; }
"\.skip"                { return T_SKIP; }
"\.ascii"               { return T_ASCII; }
"\.equ"                 { return T_EQU; }
"\.end"                 { return T_END; }

"halt"                  { return T_HALT; }
"int"                   { return T_INT; }
"iret"                  { return T_IRET; }
"call"                  { return T_CALL; }
"ret"                   { return T_RET; }
"jmp"                   { return T_JMP; }
"beq"                   { return T_BEQ; }
"bne"                   { return T_BNE; }
"bgt"                   { return T_BGT; }
"push"                  { return T_PUSH; }
"pop"                   { return T_POP; }
"xchg"                  { return T_XCHG; }
"add"                   { return T_ADD; }
"sub"                   { return T_SUB; }
"mul"                   { return T_MUL; }
"div"                   { return T_DIV; }
"not"                   { return T_NOT; }
"and"                   { return T_AND; }
"or"                    { return T_OR; }
"xor"                   { return T_XOR; }
"shl"                   { return T_SHL; }
"shr"                   { return T_SHR; }
"ld"                    { return T_LD; }
"st"                    { return T_ST; }
"csrrd"                 { return T_CSRRD; }
"csrwr"                 { return T_CSRWR; }

"%r"(1[0-5]|[0-9])      { yylval.num = atoi(yytext+2); return T_REG; }
"%sp"                   { yylval.num = 14; return T_REG; }
"%pc"                   { yylval.num = 15; return T_REG; }

"%cause"                { yylval.num = 0; return T_CSR; }
"%status"               { yylval.num = 1; return T_CSR; }
"%handler"              { yylval.num = 2; return T_CSR; }

0[xX][0-9a-fA-F]+       { yylval.num = strtol(yytext, NULL, 16); return NUMBER; }
[0-9]+                  { yylval.num = strtol(yytext, NULL, 10); return NUMBER; }

\"([^\\\"]|\\.)*\"      { yylval.str = strdup(yytext); return STRING; }

[a-zA-Z_][a-zA-Z0-9_]*  { yylval.str = strdup(yytext); return IDENT; }

":"                     { return COLON; }
","                     { return COMMA; }
"["                     { return LBRACK; }
"]"                     { return RBRACK; }
"+"                     { return PLUS; }
"-"                     { return MINUS; }
"("                     { return LPAREN; }
")"                     { return RPAREN; }
"\$"                    { return DOLLAR; }

.                       ;

%%

int yywrap(void) { return 1; }

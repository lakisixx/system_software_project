%{
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "../../inc/assembler.hpp"

void yyerror(const char *s);
int yylex(void);

extern Assembler assembler;

static std::string unquote(const char* qs){
  std::string s(qs ? qs : "");
  if(s.size()>=2 && s.front()=='"' && s.back()=='"') return s.substr(1,s.size()-2);
  return s;
}
%}

%locations

%union {
  long  num;
  char* str;
}

%token <str> IDENT
%token <num> NUMBER
%token <str> STRING

%token COLON COMMA LBRACK RBRACK PLUS MINUS DOLLAR LPAREN RPAREN
%token EOL

%token T_GLOBAL T_EXTERN T_SECTION T_WORD T_SKIP T_ASCII T_EQU T_END
%token T_HALT T_INT T_IRET T_CALL T_RET T_JMP
%token T_BEQ T_BNE T_BGT
%token T_PUSH T_POP T_XCHG
%token T_ADD T_SUB T_MUL T_DIV
%token T_NOT T_AND T_OR T_XOR T_SHL T_SHR
%token T_LD T_ST T_CSRRD T_CSRWR
%token <num> T_REG
%token <num> T_CSR

%left PLUS MINUS
%left '*' '/'
%right UMINUS

%type <num> expr
%type <num> branch_operand

%%

program : lines ;

lines :
      | lines line
      ;

line
  : opt_label stmt EOL
  | label_def stmt EOL
  | label_only EOL
  | EOL
  ;

opt_label :
          | label_def
          ;

label_only : label_def ;

label_def : IDENT COLON { assembler.defineLabel($1); free($1); };

stmt
  : directive
  | instruction
  ;

directive
  : T_GLOBAL global_list
  | T_EXTERN extern_list
  | T_SECTION IDENT        { assembler.setCurrentSection($2); free($2); }
  | T_WORD init_list
  | T_SKIP NUMBER          { assembler.skipBytes((uint32_t)$2); }
  | T_ASCII STRING         { std::string s=unquote($2); assembler.emitAscii(s); free($2); }
  | T_EQU IDENT COMMA expr { assembler.defineEqu($2,(uint32_t)$4); free($2); }
  | T_EQU IDENT COMMA IDENT MINUS IDENT
    { assembler.defineEquRel($2, $4, $6, 0);
      free($2); free($4); free($6);
    }
  | T_END                  { assembler.end(); YYACCEPT; }
  ;

global_list
  : IDENT                   { assembler.declareGlobal($1); free($1); }
  | global_list COMMA IDENT { assembler.declareGlobal($3); free($3); }
  ;

extern_list
  : IDENT                   { assembler.declareExtern($1); free($1); }
  | extern_list COMMA IDENT { assembler.declareExtern($3); free($3); }
  ;

init_list
  : init_item
  | init_list COMMA init_item
  ;

init_item
  : NUMBER { assembler.emitWord((uint32_t)$1); }
  | IDENT  { assembler.emitWordSymbol($1); free($1); }
  ;

instruction
  : T_HALT    { assembler.emitInstr(0x0,0x0,0,0,0,0); }
  | T_INT     { assembler.emitInstr(0x1,0x0,0,0,0,0); }
  | T_IRET    { assembler.emitInstr(0xB,0x0,0,0,0,0); }
  | T_RET     { assembler.emitInstr(0xA,0x0,0,0,0,0); }

  | T_CALL NUMBER
    {
      int32_t v = (int32_t)$2;
      if (v >= -2048 && v <= 2047) {
        assembler.emitInstr(0x2,0x0,15,0,0,(int16_t)v);           /* pc += D */
      } else {
        assembler.emitInstr(0x2,0x1,15,0,0,0);                    /* pc = mem[pc+0] */
        assembler.emitWord((uint32_t)$2);                         /* absolute target */
      }
    }
  | T_CALL IDENT
    {
      assembler.emitInstr(0x2,0x1,15,0,0,0);                      /* pc = mem[pc+0] */
      uint32_t litOff = assembler.currentOffset();
      assembler.emitWord(0);
      assembler.addRelocation($2, litOff, R_ABS32, 0);            /* write abs addr */
      free($2);
    }

  | T_JMP NUMBER
    {
      int32_t v = (int32_t)$2;
      if (v >= -2048 && v <= 2047) {
        assembler.emitInstr(0x3,0x0,15,0,0,(int16_t)v);           /* pc += D */
      } else {
        assembler.emitInstr(0x3,0x8,15,0,0,0);                    /* pc = mem[pc+0] */
        assembler.emitWord((uint32_t)$2);
      }
    }
  | T_JMP IDENT
    {
      assembler.emitInstr(0x3,0x8,15,0,0,0);                      /* pc = mem[pc+0] */
      uint32_t litOff = assembler.currentOffset();
      assembler.emitWord(0);
      assembler.addRelocation($2, litOff, R_ABS32, 0);
      free($2);
    }

  | T_BEQ T_REG COMMA T_REG COMMA NUMBER
    {
      int32_t v = (int32_t)$6;
      if (v >= -2048 && v <= 2047) {
        assembler.emitInstr(0x3,0x1,15,$2,$4,(int16_t)v);         /* if == pc+=D */
      } else {
        assembler.emitInstr(0x3,0x9,15,$2,$4,0);                  /* if == pc=mem[pc] */
        assembler.emitWord((uint32_t)$6);
      }
    }
  | T_BEQ T_REG COMMA T_REG COMMA IDENT
    {
      assembler.emitInstr(0x3,0x9,15,$2,$4,0);
      uint32_t litOff = assembler.currentOffset();
      assembler.emitWord(0);
      assembler.addRelocation($6, litOff, R_ABS32, 0);
      free($6);
    }

  | T_BNE T_REG COMMA T_REG COMMA NUMBER
    {
      int32_t v = (int32_t)$6;
      if (v >= -2048 && v <= 2047) {
        assembler.emitInstr(0x3,0x2,15,$2,$4,(int16_t)v);         /* if != pc+=D */
      } else {
        assembler.emitInstr(0x3,0xA,15,$2,$4,0);                  /* if != pc=mem[pc] */
        assembler.emitWord((uint32_t)$6);
      }
    }
  | T_BNE T_REG COMMA T_REG COMMA IDENT
    {
      assembler.emitInstr(0x3,0xA,15,$2,$4,0);
      uint32_t litOff = assembler.currentOffset();
      assembler.emitWord(0);
      assembler.addRelocation($6, litOff, R_ABS32, 0);
      free($6);
    }

  | T_BGT T_REG COMMA T_REG COMMA NUMBER
    {
      int32_t v = (int32_t)$6;
      if (v >= -2048 && v <= 2047) {
        assembler.emitInstr(0x3,0x3,15,$2,$4,(int16_t)v);         /* if > pc+=D */
      } else {
        assembler.emitInstr(0x3,0xB,15,$2,$4,0);                  /* if > pc=mem[pc] */
        assembler.emitWord((uint32_t)$6);
      }
    }
  | T_BGT T_REG COMMA T_REG COMMA IDENT
    {
      assembler.emitInstr(0x3,0xB,15,$2,$4,0);
      uint32_t litOff = assembler.currentOffset();
      assembler.emitWord(0);
      assembler.addRelocation($6, litOff, R_ABS32, 0);
      free($6);
    }


  | T_PUSH T_REG { assembler.emitInstr(0xC,0x0,$2,0,0,0); }
  | T_POP  T_REG { assembler.emitInstr(0xD,0x0,$2,0,0,0); }
  | T_XCHG T_REG COMMA T_REG { assembler.emitInstr(0x4,0x0,0,$2,$4,0); }

  | T_ADD  T_REG COMMA T_REG { assembler.emitInstr(0x5,0x0,$4,$4,$2,0); }
  | T_SUB  T_REG COMMA T_REG { assembler.emitInstr(0x5,0x1,$4,$4,$2,0); }
  | T_MUL  T_REG COMMA T_REG { assembler.emitInstr(0x5,0x2,$4,$4,$2,0); }
  | T_DIV  T_REG COMMA T_REG { assembler.emitInstr(0x5,0x3,$4,$4,$2,0); }

  | T_NOT  T_REG             { assembler.emitInstr(0x6,0x0,$2,$2,0,0); }
  | T_AND  T_REG COMMA T_REG { assembler.emitInstr(0x6,0x1,$4,$4,$2,0); }
  | T_OR   T_REG COMMA T_REG { assembler.emitInstr(0x6,0x2,$4,$4,$2,0); }
  | T_XOR  T_REG COMMA T_REG { assembler.emitInstr(0x6,0x3,$4,$4,$2,0); }
  | T_SHL  T_REG COMMA T_REG { assembler.emitInstr(0x7,0x0,$4,$4,$2,0); }
  | T_SHR  T_REG COMMA T_REG { assembler.emitInstr(0x7,0x1,$4,$4,$2,0); }

  | T_LD DOLLAR NUMBER COMMA T_REG
    {
      int32_t v=(int32_t)$3;
      if(v>=-2048 && v<=2047) assembler.emitInstr(0x9,0x1,$5,0,0,(int16_t)v);
      else assembler.emitLoadPoolImm($5,(uint32_t)$3);
    }
  | T_LD DOLLAR IDENT COMMA T_REG
    { assembler.emitLoadPoolSym($5,$3); free($3); }
  | T_LD T_REG COMMA T_REG
    { assembler.emitInstr(0x9,0x1,$4,$2,0,0); }
  | T_LD IDENT COMMA T_REG
    { int tmp=13; assembler.emitLoadPoolSym(tmp,$2); assembler.emitInstr(0x9,0x2,$4,tmp,0,0); free($2); }
  | T_LD NUMBER COMMA T_REG
    { int tmp=13; assembler.emitLoadPoolImm(tmp,(uint32_t)$2); assembler.emitInstr(0x9,0x2,$4,tmp,0,0); }
  | T_LD LBRACK T_REG RBRACK COMMA T_REG
    { assembler.emitInstr(0x9,0x3,$6,$3,0,0); }
  | T_LD LBRACK T_REG PLUS NUMBER RBRACK COMMA T_REG
    { assembler.emitInstr(0x9,0x2,$8,$3,0,(int16_t)$5); }
  | T_LD LBRACK T_REG PLUS IDENT RBRACK COMMA T_REG
    { int tmp=13; assembler.emitLoadPoolSym(tmp,$5); assembler.emitInstr(0x5,0x0,tmp,tmp,$3,0); assembler.emitInstr(0x9,0x3,$8,tmp,0,0); free($5); }


  | T_ST T_REG COMMA IDENT
    { int tmp=13; assembler.emitLoadPoolSym(tmp,$4); assembler.emitInstr(0x8,0x0,tmp,0,$2,0); free($4); }
  | T_ST T_REG COMMA NUMBER
    { int tmp=13; assembler.emitLoadPoolImm(tmp,(uint32_t)$4); assembler.emitInstr(0x8,0x0,tmp,0,$2,0); }
  | T_ST T_REG COMMA LBRACK T_REG RBRACK
    { assembler.emitInstr(0x8,0x0,$5,0,$2,0); }
  | T_ST T_REG COMMA LBRACK T_REG PLUS NUMBER RBRACK
    { assembler.emitInstr(0x8,0x0,$5,0,$2,(int16_t)$7); }
  | T_ST T_REG COMMA LBRACK T_REG PLUS IDENT RBRACK
    { int tmp=13; assembler.emitLoadPoolSym(tmp,$7); assembler.emitInstr(0x5,0x0,tmp,tmp,$5,0); assembler.emitInstr(0x8,0x0,tmp,0,$2,0); free($7); }

  | T_CSRRD T_CSR COMMA T_REG { assembler.emitInstr(0xE,0x0,$4,0,$2,0); }
  | T_CSRWR T_REG COMMA T_CSR { assembler.emitInstr(0xE,0x1,$2,0,$4,0); }
  ;

branch_operand
  : NUMBER        { $$ = $1; }
  | IDENT         { uint32_t off=assembler.currentOffset(); assembler.addRelocation($1,off,R_PCREL12,0); free($1); $$=0; }
  | DOLLAR NUMBER { $$ = $2; }
  ;

expr
  : NUMBER                       { $$ = $1; }
  | IDENT                        { auto it=assembler.lookupSymbol($1); if(it && it->equ) $$=it->value; else $$=0; free($1); }
  | LPAREN expr RPAREN           { $$ = $2; }
  | expr PLUS expr               { $$ = $1 + $3; }
  | expr MINUS expr              { $$ = $1 - $3; }
  | expr '*' expr                { $$ = $1 * $3; }
  | expr '/' expr                { $$ = $1 / $3; }
  | MINUS expr %prec UMINUS      { $$ = -$2; }
  ;

%%

void yyerror(const char *s){ fprintf(stderr,"parse error: %s\n",s); }

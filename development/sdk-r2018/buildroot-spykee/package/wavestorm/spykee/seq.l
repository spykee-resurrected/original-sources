/* $Id: seq.l 1312 2007-08-27 18:41:45Z bagland $ */
%{
#include "seq.tab.h"

#include "seq.h"

#include <stdlib.h>

%}

%%

[ \t]*"#".* { /* do nothing */ }
[ \t]+ { /* do nothing */ }

"("    return LPAREN;
")"    return RPAREN;
"["    return LBRACKET;
"]"    return RBRACKET;
"*"    return MULT;
"+"    return PLUS;
":"    return SEP;
","    return COMMA;
"="    return EGAL;
"\n"   return FIN;
"L0"   return L0;
"L1"   return L1;
"L2"   return L2;
"L3"   return L3;

[0-9]+ { 
	yylval.i = atoi(yytext);
    return Num;
}

[0-9]+[ \t]*s { 
	yylval.i = 1000*atoi(yytext);
    return Num;
}

[0-9]+[ \t]*ms { 
	yylval.i = atoi(yytext);
    return Num;
}

[a-zA-Z][a-zA-Z0-9_-]+ {
	yylval.str = strdup(yytext);
	return Str;
}

%%

void set_file(FILE *fp) {
	yyin = fp;
}


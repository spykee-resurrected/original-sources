/* $Id: seq.y 1312 2007-08-27 18:41:45Z bagland $ */
%{

#include "seq.tab.h"
#include "seq.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct seq *concat_seq(struct seq *s1, struct seq *s2);
struct seq *rep_seq(int num, struct seq *s1);
struct seq *rep_atom(int num, struct seq *s1);
struct seq *new_atom(int);
struct seq *concat_atom(int, struct seq *s1);
void yyerror(char *);
extern int yylex (void);

struct sequence all_sequence[50];
int cur_seq = -1;
int parse_error = 0;

%}
%union {
    int i;
    struct seq *seq;
    char *str;
};

%token  Str
%token  Num
%token  L0 L1 L2 L3
%token  SEP EGAL COMMA
%token  PLUS MULT
%token  LPAREN RPAREN
%token  LBRACKET RBRACKET
%token  FIN

%right PLUS
%left MULT
%left SEP

%type <seq> Sequences Atom
%type <i> Num Item
%type <str> Str

%%
Input:
Input Ligne
| /* vide */
;

Ligne:
FIN
| LBRACKET Str RBRACKET {  cur_seq++; all_sequence[cur_seq].id = $2; }
| L0 EGAL Sequences FIN { all_sequence[cur_seq].l0 = $3; }
| L1 EGAL Sequences FIN { all_sequence[cur_seq].l1 = $3; }
| L2 EGAL Sequences FIN { all_sequence[cur_seq].l2 = $3; }
| L3 EGAL Sequences FIN { all_sequence[cur_seq].l3 = $3; }
;

Sequences:
  Sequences PLUS Sequences { $$ = concat_seq($1, $3); }
| Num MULT LPAREN Atom RPAREN { $$ = rep_atom($1, $4); }
| Num MULT LPAREN Sequences RPAREN { $$ = rep_seq($1, $4); } 
;

Atom:
  Item { $$ = new_atom($1); }
| Atom SEP Item { $$ = concat_atom($3, $1);}
;

Item:
Num COMMA Num { $$ = ($1 & 0x3FFFFFFF) | ((!!$3) << 31) | (1 << 30); }
| Num { $$ = $1; }

%%

struct seq *concat_seq(struct seq *s1, struct seq *s2) {
	s1->next = s2;
	
	return s1;
}

struct seq *rep_seq(int num, struct seq *s1) {
	struct seq *new_seq;
	struct seq *iter;
	
	/* new seq */
	new_seq = (struct seq *) malloc(sizeof(struct seq));
	memset((char *) new_seq, 0, sizeof(struct seq));
	new_seq->type = SEQ_COMPOSE;
	new_seq->num_rep = num;
	new_seq->next = NULL;
	new_seq->data.seq = s1;
	
	/* update parent of childs */
	iter = s1;
	while (iter != NULL) {
		iter->parent = new_seq;
		iter = iter->next;
	}
	
	return new_seq;
}

struct seq *rep_atom(int num, struct seq *s1) {
	s1->num_rep = num;
	return s1;
}

struct seq *new_atom(int i) {
	struct seq *new_seq;
	struct seq_array *new_array;
	
	/* new array */
	new_array = (struct seq_array *) malloc(sizeof(struct seq_array));
	memset((char *) new_array, 0, sizeof(struct seq_array));
	new_array->n = 1;
	new_array->array[0] = i;
	
	/* new seq */
	new_seq = (struct seq *) malloc(sizeof(struct seq));
	memset((char *) new_seq, 0, sizeof(struct seq));
	new_seq->type = SEQ_ARRAY;
	new_seq->num_rep = 0;
	new_seq->next = new_seq->parent = NULL;
	new_seq->data.array = new_array;
	
	return new_seq;
}

struct seq *concat_atom(int i, struct seq *s) {
	s->data.array->array[s->data.array->n] = i;
	s->data.array->n++;
	return s;
}

void yyerror(char *s) {
	parse_error = 1;
}

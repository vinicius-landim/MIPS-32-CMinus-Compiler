#ifndef _CGEN_H_
#define _CGEN_H_

#include "globals.h"
#include "parser.tab.h"
#include "symtab.h"

//Operações intermediárias
typedef enum {
    OPND_EMPTY,
    OPND_NUM,
    OPND_TEMP,
    OPND_SCOPE,
    OPND_LABEL,
    OPND_TYPE,
    OPND_SYMB
} OpndKind;

typedef enum {
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_SLL, OP_SRL,
    OP_ASSIGN, 
    OP_JUMP,
    OP_BEQ, OP_BNE, OP_BLT, OP_BGT, OP_BLE, OP_BGE,
    OP_LABEL,
    OP_FUNC, OP_ENDFUNC, 
    OP_ARG, OP_ARG_ARR, OP_PARAM,
    OP_CALL,
    OP_ALLOCVAR, OP_ALLOCARR,
    OP_LOADVAR, OP_LOADARR, OP_LOADIMM,
    OP_STOREVAR, OP_STOREARR,
    OP_RETURN,
    OP_IN, OP_OUT,
    OP_SYSIN, OP_SYSOUT,
    OP_HALT,
    OP_HDREAD,
    OP_HDWRITE,
    OP_SAVEINST,
    OP_RUNP,
    OP_SETBASE,
    OP_SAVECONTEXT,
    OP_RESTCONTEXT,
    OP_LCDOUT,
    OP_LCDOUTW,
    OP_SETQUANTUM,
    OP_EPCREAD, OP_EPCWRITE,
    OP_EXCPREAD,
    OP_MEMREAD, OP_MEMWRITE
} OpKind;

typedef struct {
    OpndKind kind;
    union {
        int imm;
        int reg_id;
        char *label_name;
        char *type_name;
        char *scope_name;
        Symbol s_node;
    } content;
} Operand;

typedef struct QuadList {
    OpKind op;
    Operand arg1;
    Operand arg2;
    Operand arg3;
    struct QuadList* next;
} Quad;

extern Quad* headQuad;
extern Quad* currentQuad;

void printIntermediateCode(FILE *listing);
void generateIntermediateCode(TreeNode *AST);

#endif
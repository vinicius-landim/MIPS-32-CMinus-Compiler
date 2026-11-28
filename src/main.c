#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "globals.h"
#include "util.h"
#include "analyze.h" 
#include "symtab.h"
#include "cgen.h"
#include "assembly.h"
#include "binary.h"

extern FILE *yyin;
extern int yyparse(void);
extern TreeNode *AST;
extern Quad *headQuad;

int lineNo = 1;
FILE *source = NULL;
CompileMode compileMode = MODE_USER;

int main(int argc, char **argv) {
    int parseStatus;
    const char *inputFile = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--os") == 0) {
            compileMode = MODE_OS;
        } else if (strcmp(argv[i], "--user") == 0) {
            compileMode = MODE_USER;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "Opcao desconhecida: '%s'\n", argv[i]);
            fprintf(stderr, "Uso: %s [--os|--user] <arquivo_entrada>\n", argv[0]);
            return 1;
        } else if (inputFile == NULL) {
            inputFile = argv[i];
        } else {
            fprintf(stderr, "Informe apenas um arquivo de entrada\n");
            return 1;
        }
    }

    if (inputFile == NULL) {
        fprintf(stderr, "Uso: %s [--os|--user] <arquivo_entrada>\n", argv[0]);
        return 1;
    }

    source = fopen(inputFile, "r");
    if (source == NULL) {
        fprintf(stderr, "Erro ao abrir arquivo de entrada: '%s'\n", inputFile);
        return 1;
    }

    yyin = source;
    lineNo = 1;

    //análise léxica e sintática
    parseStatus = yyparse();

    fclose(source);
    source = NULL;

    if (parseStatus != 0)
        return 1;

    if (AST != NULL) {
		//análise semântica
        buildSymtab(AST);
        typeCheck(AST);
        generateIntermediateCode(AST);
        printTreeGraphviz(AST);
        generateAssembly(headQuad);

        FILE *symtabFile = fopen("output_files/tabela_simbolos.txt", "w");
        FILE *gciFile = fopen("output_files/codigo_intermediario.txt", "w");
        FILE *assemblyFile = fopen("output_files/codigo_assembly.txt", "w");
        FILE *binFile = fopen("output_files/codigo_binario.txt", "w");
        if (symtabFile == NULL || gciFile == NULL) {
            fprintf(stderr, "Erro ao criar arquivo. Verifique se a pasta 'output_files' existe\n");
        } else {
            printSymTab(symtabFile);
            fclose(symtabFile);
            printf("Tabela de Simbolos gerada: output_files/tabela_simbolos.txt\n");
            printIntermediateCode(gciFile);
            fclose(gciFile);
            printf("Codigo intermediario gerado: output_files/codigo_intermediario.txt\n");
            printAssembly(assemblyFile);
            fclose(assemblyFile);
            printf("Codigo assembly gerado: output_files/codigo_assembly.txt\n");
            generateBinary(headAsm, binFile);
            printf("Codigo binário gerado: output_files/codigo_binario.txt\n");
            fclose(binFile);
        }
    }

    return 0;
}
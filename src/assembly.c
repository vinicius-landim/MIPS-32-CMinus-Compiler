#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "globals.h"
#include "symtab.h"
#include "cgen.h"
#include "assembly.h"
#include "util.h"

#define RAM_SIZE 1024
#define MAX_PENDING_PARAMS 8

#define SYSREG_ADDR_EXCP_PC  0
#define SYSREG_ADDR_EXCP     1
#define SYSREG_ADDR_KPC      2
#define SYSREG_ADDR_DM_BASE  3
#define SYSREG_ADDR_QUANTUM  4

AsmInstr *headAsm = NULL;
AsmInstr *currentAsm = NULL;

static int pendingParams[MAX_PENDING_PARAMS];
static int pendingParamCount = 0;
static int regInUse[27] = {0};

static AsmInstr* createNode(AsmOp op, AsmFormat format) {
    AsmInstr *newA = (AsmInstr*)malloc(sizeof(AsmInstr));
    newA->op = op;
    newA->format = format;
    newA->next = NULL;
    
    if (headAsm == NULL) {
        headAsm = newA;
        currentAsm = newA;
    } else {
        currentAsm->next = newA;
        currentAsm = newA;
    }
    return newA;
}

void emitAsmR(AsmOp op, int rs, int rt, int rd, int shamt) {
    AsmInstr *instr = createNode(op, FORMAT_R);
    instr->type.r.rs = rs;
    instr->type.r.rt = rt;
    instr->type.r.rd = rd;
    instr->type.r.shamt = shamt;
}

void emitAsmI(AsmOp op, int rs, int rt, int imm) {
    AsmInstr* instr = createNode(op, FORMAT_I);
    instr->type.i.rs = rs;
    instr->type.i.rt = rt;
    instr->type.i.imm = imm;
    instr->type.i.label_name = NULL;
}

void emitAsmIBranch(AsmOp op, int rs, int rt, char *target) {
    AsmInstr* instr = createNode(op, FORMAT_I);
    instr->type.i.rs = rs;
    instr->type.i.rt = rt;
    instr->type.i.imm = 0;
    instr->type.i.label_name = copyString(target);
}

void emitAsmJ(AsmOp op, char *target) {
    AsmInstr *instr = createNode(op, FORMAT_J);
    instr->type.j.target_name = copyString(target);
}

void emitAsmLabel(char *label) {
    AsmInstr *instr = createNode(ASM_LABEL, FORMAT_LABEL);
    instr->type.label.label_name = copyString(label);
}

int getPhysicalReg(int virtual_reg) {
    if (virtual_reg <= 0) return 0; // Fallback
    return ((virtual_reg - 1) % 25) + 2; 
}

static void freeReg(Operand op){
    if(op.kind == OPND_TEMP){
        int regPhys = getPhysicalReg(op.content.reg_id);
        if (regPhys >= 2 && regPhys <= 26)
            regInUse[regPhys] = 0;
    }
}

static void markReg(Operand op){
    if(op.kind == OPND_TEMP){
        int regPhys = getPhysicalReg(op.content.reg_id);
        if (regPhys >= 2 && regPhys <= 26)
            regInUse[regPhys] = 1;
    }
}

static void updateRegsInUse(Quad *curr){
    //desmarcar registradores de uso único
    switch(curr->op){
        case OP_HDWRITE:
            freeReg(curr->arg1); //dado
            freeReg(curr->arg2); //trilha
            freeReg(curr->arg3); //setor
            break;
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
        case OP_LOADARR: case OP_HDREAD:
            freeReg(curr->arg2);
            freeReg(curr->arg3);
            break;
        case OP_BEQ: case OP_BNE: case OP_BLT: case OP_BGT: case OP_BLE: case OP_BGE:
        case OP_LCDOUT: case OP_LCDOUTW: case OP_SAVEINST: case OP_MEMWRITE:
            freeReg(curr->arg1);
            freeReg(curr->arg2);
            break;
        case OP_STOREVAR: case OP_OUT: case OP_SYSOUT: case OP_MEMREAD: case OP_SLL: case OP_SRL:
            freeReg(curr->arg2);
            break;
        case OP_STOREARR:
            freeReg(curr->arg2); //valor
            freeReg(curr->arg3); //indice
            break;
        case OP_PARAM: case OP_RETURN: case OP_SETBASE: case OP_SETQUANTUM: case OP_EPCWRITE:
            freeReg(curr->arg1);
            break;
        default: break;
    }

    //marcar registradores com resultados
    switch(curr->op) {
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_SLL: case OP_SRL:
        case OP_LOADVAR: case OP_LOADARR: case OP_LOADIMM:
        case OP_IN: case OP_SYSIN:
        case OP_EXCPREAD: case OP_EPCREAD:
        case OP_HDREAD: case OP_MEMREAD:
            markReg(curr->arg1);
            break;
        case OP_CALL: {
            Symbol s = curr->arg2.content.s_node;
            if (s != NULL && s->type != Void) {
                markReg(curr->arg1);
            }
            break;
        }
        default:
            break;
    }
}

static void insertParamList(int reg) {
    if (pendingParamCount >= MAX_PENDING_PARAMS) {
        fprintf(stderr, "Erro: quantidade maxima de parametros excedida (%d).\n", MAX_PENDING_PARAMS);
        exit(1);
    }
    pendingParams[pendingParamCount++] = reg;
}

void generateAssembly(Quad *headGCI){
    Quad *curr = headGCI;
    headAsm = NULL;
    currentAsm = NULL;
    pendingParamCount = 0;
    char current_func_name[256] = "";
    
    // registradores especiais MIPS
    int zero = 0;
    int inout = 1;
    int temp = 27;
    int ret = 28;
    int sp = 29;
    int fp = 30;
    int ra = 31;
   
    emitAsmI(ASM_ADDI, zero, sp, RAM_SIZE-32);
    emitAsmI(ASM_ADDI, zero, fp, RAM_SIZE-32);
    emitAsmI(ASM_ADDI, sp, sp, -1);
    emitAsmJ(ASM_J, "main");

    while(curr != NULL){
        switch(curr->op){
            case OP_PARAM: {
                int rt = getPhysicalReg(curr->arg1.content.reg_id);
                insertParamList(rt);
                break;
            }
            case OP_FUNC: {
                Symbol s = curr->arg2.content.s_node;
                strcpy(current_func_name, s->name);
                emitAsmLabel(s->name);
                //$ra salvo no slot 1 do frame
                if(strcmp(s->name, "main") == 0) break;
                emitAsmI(ASM_SW, fp, ra, -1);
                break;
            }
            case OP_ENDFUNC: {
                if (strcmp(current_func_name, "main") == 0) {
                    emitAsmI(ASM_ENDP, zero, zero, 0); 
                } else {
                    char end_label[300];
                    sprintf(end_label, "END_%s", current_func_name);
                    emitAsmLabel(end_label);
    
                    //restaura $ra
                    emitAsmI(ASM_LW, fp, ra, -1);
                    //ajusta sp para a posição: $sp original estava exata 1 posição acima do ofp
                    emitAsmI(ASM_ADDI, fp, sp, 1);
                    //restaura $ofp
                    emitAsmI(ASM_LW, fp, fp, 0);
                    //jr para retorno
                    emitAsmR(ASM_JR, ra, zero, zero, 0);
                }
                break;
            }
            case OP_RETURN: {
                if (curr->arg1.kind != OPND_EMPTY) {
                    int rt = getPhysicalReg(curr->arg1.content.reg_id);
                    emitAsmR(ASM_ADD, rt, zero, ret, 0); 
                }

                //jump para fim de função
                char end_label[300];
                sprintf(end_label, "END_%s", current_func_name);
                emitAsmJ(ASM_J, end_label);
                break;
            }
            case OP_CALL: {
                Symbol s = curr->arg2.content.s_node;
                int numParams = curr->arg3.content.imm;

                int savedRegs[27] = {0};
                int countSavedRegs = 0;

                for(int i=1; i<=26; i++){
                    if(regInUse[i] == 1){
                        savedRegs[i] = 1;
                        countSavedRegs++;
                    }
                }

                if(countSavedRegs > 0){
                    emitAsmI(ASM_ADDI, sp, sp, -countSavedRegs);
                    int offset = 0;
                    for(int i=1; i<=26; i++){
                        if(savedRegs[i] == 1){
                            emitAsmI(ASM_SW, sp, i, offset);
                            offset++;
                        }
                    }
                }

                //$ofp armazenado 
                emitAsmI(ASM_ADDI, sp, sp, -1);
                emitAsmI(ASM_SW, sp, fp, 0);
                
                //$fp deslocado para a base
                emitAsmR(ASM_ADD, sp, zero, fp, 0);
                //reservar espaço do $ra
                emitAsmI(ASM_ADDI, sp, sp, -1);
                
                //armazenar os parâmetros sequencialmente
                int startIdx = pendingParamCount - numParams;
                for (int i = startIdx; i < pendingParamCount; i++) {
                    emitAsmI(ASM_ADDI, sp, sp, -1);
                    emitAsmI(ASM_SW, sp, pendingParams[i], 0);
                }
                pendingParamCount -= numParams;

                // jal funct
                emitAsmJ(ASM_JAL, s->name);

                //carregar registradores armazenados
                if(countSavedRegs > 0){
                    int offset = 0;
                    for(int i=1; i<=26; i++){
                        if(savedRegs[i]==1){
                            emitAsmI(ASM_LW, sp, i, offset);
                            offset++;
                        }
                    }
                    emitAsmI(ASM_ADDI, sp, sp, countSavedRegs);
                }

                //salvar valor retornado em um registrador
                if(s->type != Void){
                    int rt_return = getPhysicalReg(curr->arg1.content.reg_id);
                    emitAsmR(ASM_ADD, ret, zero, rt_return, 0);
                }
                
                break;
            }
            case OP_ALLOCVAR: {
                Symbol s = curr->arg1.content.s_node;
                if(strcmp(s->scope, "global") == 0){
                    //global: o endereço é estático (s->memloc) 
                } else {
                    // addi $sp, $sp, -1 
                    emitAsmI(ASM_ADDI, sp, sp, -1);
                }
                break;
            }
            case OP_ALLOCARR: {
                Symbol s = curr->arg1.content.s_node;
                int size = curr->arg2.content.imm; 
                if(strcmp(s->scope, "global") == 0){
                    //global: o endereço é estático (s->memloc)
                } else {
                    //reserva espaço do ponteiro e do array
                    emitAsmI(ASM_ADDI, sp, sp, -(size+1));
                    //primeiro slot da array (addr=fp+frameloc) é o endereço base (vet[0])
                    int frameloc = -(s->memloc + 2);
                    emitAsmI(ASM_SW, fp, sp, frameloc);
                }
                break;
            }
            case OP_STOREVAR: {
                Symbol s = curr->arg1.content.s_node;
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                
                if (strcmp(s->scope, "global") == 0) {
                    emitAsmI(ASM_SW, zero, rt, s->memloc); //inserção na base da memória
                } else {
                    int frameloc = -(s->memloc + 2);
                    emitAsmI(ASM_SW, fp, rt, frameloc);
                }
                break;
            }
            case OP_STOREARR: {
                Symbol s = curr->arg1.content.s_node;
                int rs_value = getPhysicalReg(curr->arg2.content.reg_id);
                int rs_index = getPhysicalReg(curr->arg3.content.reg_id);
                
                if (strcmp(s->scope, "global") == 0) {
                    emitAsmR(ASM_ADD, zero, rs_index, temp, 0); // temp = index
                    emitAsmI(ASM_SW, temp, rs_value, s->memloc); // mem[index + memloc] = value
                } else {
                    int frameloc = -(s->memloc+2);
                    //carrega o ponteiro da array para o $temp
                    emitAsmI(ASM_LW, fp, temp, frameloc);
                    //temp = temp + index
                    emitAsmR(ASM_ADD, temp, rs_index, temp, 0);
                    //guarda o valor no endereço exato
                    emitAsmI(ASM_SW, temp, rs_value, 0); // sw value, 0(temp)
                }
                break;
            }
            case OP_LOADVAR: {
                Symbol s = curr->arg2.content.s_node;
                int rt_dest = getPhysicalReg(curr->arg1.content.reg_id);
                
                if (s->kind == SYMB_ARR) {
                    if (strcmp(s->scope, "global") == 0) {
                        emitAsmI(ASM_ADDI, zero, rt_dest, s->memloc); //endereço = 0 + memloc
                    } else {
                        int frameloc = -(s->memloc + 2);
                        emitAsmI(ASM_LW, fp, rt_dest, frameloc); 
                    }
                } else {
                    if (strcmp(s->scope, "global") == 0) {
                        emitAsmI(ASM_LW, zero, rt_dest, s->memloc); 
                    } else {
                        int frameloc = -(s->memloc+2);
                        emitAsmI(ASM_LW, fp, rt_dest, frameloc);
                    }
                }
                break;
            }
            case OP_LOADARR: {
                Symbol s = curr->arg2.content.s_node;
                int rt_dest = getPhysicalReg(curr->arg1.content.reg_id);
                int rs_index = getPhysicalReg(curr->arg3.content.reg_id);
                
                if (strcmp(s->scope, "global") == 0) {
                    emitAsmR(ASM_ADD, zero, rs_index, temp, 0); //temp = index
                    emitAsmI(ASM_LW, temp, rt_dest, s->memloc); //dest = mem[index + memloc]
                } else {
                    int frameloc = -(s->memloc+2);
                    //carrega o ponteiro do frame para o $temp
                    emitAsmI(ASM_LW, fp, temp, frameloc);
                    //temp = temp + index
                    emitAsmR(ASM_ADD, temp, rs_index, temp, 0);
                    //lê o valor no endereço exato
                    emitAsmI(ASM_LW, temp, rt_dest, 0); // lw dest, 0(temp)
                }
                break;
            }
            case OP_LOADIMM: {
                int rt_dest = getPhysicalReg(curr->arg1.content.reg_id);
                int value = curr->arg2.content.imm;
                // addi rt, $0, value
                emitAsmI(ASM_ADDI, zero, rt_dest, value);
                break;
            }
            case OP_ADD: {
                int rd = getPhysicalReg(curr->arg1.content.reg_id);
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg3.content.reg_id);
                emitAsmR(ASM_ADD, rs, rt, rd, 0); 
                break;
            }
            case OP_SUB: {
                int rd = getPhysicalReg(curr->arg1.content.reg_id);
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg3.content.reg_id);
                emitAsmR(ASM_SUB, rs, rt, rd, 0); 
                break;
            }
            case OP_MUL: {
                int rd = getPhysicalReg(curr->arg1.content.reg_id);
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg3.content.reg_id);
                emitAsmR(ASM_MUL, rs, rt, rd, 0); 
                break;
            }
            case OP_DIV: {
                int rd = getPhysicalReg(curr->arg1.content.reg_id);
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg3.content.reg_id);
                emitAsmR(ASM_DIV, rs, rt, rd, 0); 
                break;
            }
            case OP_SLL: {
                int rd = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                int shamt = curr->arg3.content.imm;
                emitAsmR(ASM_SLL, zero, rt, rd, shamt);
                break;
            }
            case OP_SRL: {
                int rd = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                int shamt = curr->arg3.content.imm;
                emitAsmR(ASM_SRL, zero, rt, rd, shamt);
                break;
            }
            case OP_JUMP: {
                // j target
                emitAsmJ(ASM_J, curr->arg1.content.label_name);
                break;
            }
            case OP_LABEL: {
                emitAsmLabel(curr->arg1.content.label_name);
                break;
            } 
            case OP_BEQ: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmIBranch(ASM_BEQ, rs, rt, curr->arg3.content.label_name);
                break;
            }
            case OP_BNE: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmIBranch(ASM_BNE, rs, rt, curr->arg3.content.label_name);
                break;
            }
            case OP_BGT: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmIBranch(ASM_BGT, rs, rt, curr->arg3.content.label_name);
                break;
            }
            case OP_BLT: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmIBranch(ASM_BLT, rs, rt, curr->arg3.content.label_name);
                break;
            }
            case OP_BGE: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmIBranch(ASM_BGE, rs, rt, curr->arg3.content.label_name);
                break;
            }
            case OP_BLE: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmIBranch(ASM_BLE, rs, rt, curr->arg3.content.label_name);
                break;
            }
            case OP_IN: {
                int rt_dest = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_IN, zero, rt_dest, 0);
                break;
            }
            case OP_OUT: {
                int rs_src = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmI(ASM_OUT, rs_src, zero, 0);
                break;
            }
            case OP_SYSIN: {
                int rt_dest = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_SYSIN, zero, zero, 0);
                emitAsmR(ASM_ADD, inout, zero, rt_dest, 0); //voltar do SO inserindo no registrador solicitado
                break;
            }
            case OP_SYSOUT: {
                int rs_src = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmR(ASM_ADD, zero, rs_src, inout, 0); //copiar valor de saída para o $io
                emitAsmI(ASM_SYSOUT, zero, zero, 0);
                break;
            }
            case OP_HALT: {
                emitAsmI(ASM_HALT, zero, zero, 0);
                break;
            }
            case OP_HDREAD: {
                int rd = getPhysicalReg(curr->arg1.content.reg_id);
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg3.content.reg_id);
                emitAsmR(ASM_HDR, rs, rt, rd, 0);
                break;
            }
            case OP_HDWRITE: {
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg3.content.reg_id);
                emitAsmI(ASM_HDA, rs, rt, 0);
                rs = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_HDW, rs, zero, 0);
                break;
            }
            case OP_SAVEINST: {
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_SINST, rs, rt, 0);
                break;
            }
            case OP_RUNP: {
                emitAsmI(ASM_RUNP, zero, zero, 0);
                break;
            }
            case OP_SETBASE: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_MTSR, rs, zero, SYSREG_ADDR_DM_BASE);
                break;
            }
            case OP_SAVECONTEXT:{
                for(int i=1; i<32; i++){
                    emitAsmI(ASM_SW, zero, i, RAM_SIZE-i);
                }
                break;
            }
            case OP_RESTCONTEXT:{
                for(int i=1; i<32; i++){
                    emitAsmI(ASM_LW, zero, i, RAM_SIZE-i);
                }
                break;
            }
            case OP_LCDOUT: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmI(ASM_OLCD, rs, rt, 0);
                break;
            }
            case OP_LCDOUTW: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                int rt = getPhysicalReg(curr->arg2.content.reg_id);
                emitAsmI(ASM_OLCDW, rs, rt, 0);
                break;
            }
            case OP_SETQUANTUM: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_MTSR, rs, zero, SYSREG_ADDR_QUANTUM);
                break;
            }
            case OP_EXCPREAD: {
                int rt = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_MFSR, zero, rt, SYSREG_ADDR_EXCP);
                break;
            }
            case OP_EPCWRITE: {
                int rs = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_MTSR, rs, zero, SYSREG_ADDR_EXCP_PC);
                break;
            }
            case OP_EPCREAD: {
                int rt = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_MFSR, zero, rt, SYSREG_ADDR_EXCP_PC);
                break;
            }
            case OP_MEMREAD: {
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_LW, rs, rt, 0);
                break;
            }
            case OP_MEMWRITE: {
                int rs = getPhysicalReg(curr->arg2.content.reg_id);
                int rt = getPhysicalReg(curr->arg1.content.reg_id);
                emitAsmI(ASM_SW, rs, rt, 0);
                break;
            }
            default: break;
        }
        updateRegsInUse(curr);
        curr = curr->next;
    }
}

static const char* asmOpToString(AsmOp op){
    switch(op){
        case ASM_ADD:   return "add";
        case ASM_SUB:   return "sub";
        case ASM_MUL:   return "mul";
        case ASM_DIV:   return "div";
        case ASM_SLL:   return "sll";
        case ASM_SRL:   return "srl";
        case ASM_ADDI:  return "addi";
        case ASM_LW:    return "lw";
        case ASM_SW:    return "sw";
        case ASM_BEQ:   return "beq";
        case ASM_BNE:   return "bne";
        case ASM_BLT:   return "blt";
        case ASM_BGT:   return "bgt";
        case ASM_BLE:   return "ble";
        case ASM_BGE:   return "bge";
        case ASM_J:     return "j";
        case ASM_JAL:   return "jal";
        case ASM_JR:    return "jr";
        case ASM_HALT:  return "halt";
        case ASM_IN:    return "in";
        case ASM_OUT:   return "out";
        case ASM_SYSIN: return "sysin";
        case ASM_SYSOUT:return "sysout";
        case ASM_HDR:   return "hdr";
        case ASM_HDA:   return "hda";
        case ASM_HDW:   return "hdw";
        case ASM_SINST: return "sinst";
        case ASM_ENDP:  return "endp";
        case ASM_RUNP:  return "runp";
        case ASM_MTSR:  return "mtsr";
        case ASM_MFSR:  return "mfsr";
        case ASM_OLCD:  return "olcd";
        case ASM_OLCDW: return "olcdw";
        default:        return "unknown";
    }
}

static const char* printReg(int reg_id){
    static const char* reg_names[32] = {
        "$zero",
        "$io", "$t2", "$t3", "$t4", "$t5", "$t6", "$t7", "$t8", "$t9", "$t10", "$t11", "$t12", "$t13", "$t14", "$t15", "$t16", "$t17", "$t18", "$t19", "$t20", "$t21", "$t22", "$t23", "$t24", "$t25", "$t26", "$tmp", "$ret",
        "$sp", // $sp = $29
        "$fp", // $fp = #30
        "$ra"  // $ra = $31
    };

    if(reg_id >= 0 && reg_id <= 31){
        return reg_names[reg_id];
    }
    
    return "$?"; //fallback
}

void printAssembly(FILE *listing){
    AsmInstr *curr = headAsm;

    while(curr != NULL){
        if(curr->format == FORMAT_LABEL) {
            fprintf(listing, "%s:\n", curr->type.label.label_name);
        } 
        else {
            fprintf(listing, "    "); 
            const char* opName = asmOpToString(curr->op);

            switch (curr->format) {
                case FORMAT_R:{
                    if (curr->op == ASM_JR) {
                        fprintf(listing, "%s %s\n", opName, printReg(curr->type.r.rs));
                    }
                    else if (curr->op == ASM_SLL || curr->op == ASM_SRL) {
                        // op rd, rt, shamt
                        fprintf(listing, "%s %s, %s, %d\n", opName, printReg(curr->type.r.rd), printReg(curr->type.r.rt), curr->type.r.shamt);
                    }
                    else {
                        // op rd, rs, rt
                        fprintf(listing, "%s %s, %s, %s\n", opName, printReg(curr->type.r.rd), printReg(curr->type.r.rs), printReg(curr->type.r.rt));
                    }
                    break;
                }
                case FORMAT_I:{
                    if (curr->op == ASM_IN) {
                        fprintf(listing, "%s %s\n", opName, printReg(curr->type.i.rt));
                    } 
                    else if (curr->op == ASM_OUT || curr->op == ASM_HDW) {
                        fprintf(listing, "%s %s\n", opName, printReg(curr->type.i.rs));
                    }
                    else if (curr->op == ASM_LW || curr->op == ASM_SW || curr->op == ASM_SINST) {
                        // memória: op rt, offset(rs) (Ex: lw $1, -2($30))
                        fprintf(listing, "%s %s, %d(%s)\n", opName, printReg(curr->type.i.rt), curr->type.i.imm, printReg(curr->type.i.rs));
                    }
                    else if (curr->op == ASM_BEQ || curr->op == ASM_BNE || curr->op == ASM_BLT || curr->op == ASM_BGT || curr->op == ASM_BLE || curr->op == ASM_BGE) {
                        // branch: op rs, rt, offset (Ex: beq $1, $2, 15)
                        fprintf(listing, "%s %s, %s, %s\n", opName, printReg(curr->type.i.rs), printReg(curr->type.i.rt), curr->type.i.label_name);                    
                    } 
                    else if (curr->op == ASM_OLCD || curr->op == ASM_HDA){
                        fprintf(listing, "%s %s, %s\n", opName, printReg(curr->type.i.rs), printReg(curr->type.i.rt));
                    }
                    else if (curr->op == ASM_MTSR){
                        fprintf(listing, "%s %s, %d\n", opName, printReg(curr->type.i.rs), curr->type.i.imm);
                    }
                    else if (curr->op == ASM_MFSR){
                        fprintf(listing, "%s %s, %d\n", opName, printReg(curr->type.i.rt), curr->type.i.imm);
                    }
                    else if (curr->op == ASM_HALT || curr->op == ASM_RUNP || curr->op == ASM_ENDP || curr->op == ASM_SYSIN || curr->op == ASM_SYSOUT) {
                        fprintf(listing, "%s\n", opName);
                    }
                    else {
                        // imediato: op rt, rs, imm (Ex: addi $1, $0, 5)
                        fprintf(listing, "%s %s, %s, %d\n", opName, printReg(curr->type.i.rt), printReg(curr->type.i.rs), curr->type.i.imm);
                    }
                    break;
                }
                case FORMAT_J:{
                    // tipo J: op target (Ex: j L1 / jal main)
                    fprintf(listing, "%s %s\n", opName, curr->type.j.target_name);
                    break;
                }
                default: break;
            }
        }
        curr = curr->next;
    }
}
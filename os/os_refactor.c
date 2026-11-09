int LCD_START;
int LCD_MENU;
int LCD_SINGLE_TASKING;
int LCD_MULTI_TASKING;
int LCD_ERROR;
int LCD_SELECT_PROC;
int LCD_PROC_FINISHED;
int LCD_LIST_BEGIN;
int LCD_LIST_PROGRAM;
int LCD_LIST_END;
int LCD_PROCS_MENU;
int LCD_RENAME_NEWNAME;
int LCD_RENAME_SUCCESS;
int LCD_DELETE_SUCCESS;
int LCD_NUM_PROCS;
int LCD_PROGRAM_PUSH;

int ERR_INVALID_OPTION;
int ERR_PROG_NOT_FOUND;
int ERR_ID_IN_USE;
int ERR_INVALID_COUNT;

int FILE_TABLE_TRACK;
int FILE_ENTRY_SIZE;
int USER_PROC_BASE;

int INTRP_ENDPROG;
int INTRP_QUANTUM;

int MAX_PROGRAMS;
int MAX_PROCS;
int QUANTUM;
int NO_SLOT;

int progs_id[10];
int progs_track[10];
int progs_size[10];
int progs_hdstatus[10];

int bcp_program[10];
int bcp_epc[10];
int bcp_base[10];
int bcp_pointer;

int proc_queue[10];

void load_file_table(void){
    int i;
    int j;
    i = 0;
    j = 0;
    while(i < MAX_PROGRAMS){
        progs_id[i] = hd_read(FILE_TABLE_TRACK, j);
        progs_track[i] = hd_read(FILE_TABLE_TRACK, j+1);
        progs_size[i] = hd_read(FILE_TABLE_TRACK, j+2);
        progs_hdstatus[i] = hd_read(FILE_TABLE_TRACK, j+3);
        i = i+1;
        j = j+FILE_ENTRY_SIZE;
    }
}

void init_proc_base(void){
    int i;
    i = 0;
    while(i < MAX_PROCS){
        bcp_base[i] = 1024 + i*1024;
        i = i+1;
    }
}

void init_os(void){
    init_proc_base();
    load_file_table();
}

int find_program_slot(int prog_id){
    int i;
    i = 0;
    while(i < MAX_PROGRAMS){
        if(progs_hdstatus[i] == 1){
            if(progs_id[i] == prog_id){
                return i;
            }
        }
        i = i + 1;
    }
    return NO_SLOT;
}

void load_program(int prog_slot){
    int i;
    int inst;
    int track;
    int size;

    i=0;
    track = progs_track[prog_slot];
    size = progs_size[prog_slot];

    while(i < size){
        inst = hd_read(track, i);
        save_inst(inst, USER_PROC_BASE+i);
        i = i+1;
    }
}

void exec_process(int proc){ //atualizar para usar tratamento de interrupção
    load_program(bcp_program[proc]);
    save_context();
    setbase(bcp_base[proc]);
    runp();
    setbase(0);
    restore_context();
}

void single_tasking(void){
    int prog_id;
    int prog_slot;

    lcd_display(LCD_SELECT_PROC, 0);
    prog_id = input();
    prog_slot = find_program_slot(prog_id);

    if(prog_slot == NO_SLOT){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        bcp_program[0] = prog_slot;
        lcd_display(LCD_SINGLE_TASKING, prog_id);
        setquantum(0);
        exec_process(0);
        lcd_display_wait(LCD_PROC_FINISHED, prog_id);
    }
}

void interruption_handler(int intrp_id, int proc_id){
    if(intrp_id == INTRP_ENDPROG){
        //remover da fila de processos
    }
    else if(intrp_id == INTRP_QUANTUM){
        bcp_epc[proc_id] = read_epc();
    }
}

void scheduler(int num_procs){
    int proc_id;
    int curr_prog;
    int queue_size;
    int intrp_id;

    proc_id = 0;
    queue_size = num_procs;

    while(queue_size > 0){
        curr_prog = proc_queue[proc_id];
        load_program(curr_prog);

        epc_write(bcp_epc[proc_id]);
        save_context();
        setbase(proc_id);
        restore_context();

        run();

        save_context();
        setbase(0);
        restore_context();
        
        intrp_id = get_exception_id();
        interruption_handler(intrp_id, proc_id);

        /*TODO: NECESSÁRIO VARRER OS 'proc_id' CONSIDERANDO AQUELES QUE NÃO TERMINARAM
            - varrer vetor de processos em andamento
            - selecionar o imediatamente após
        */
        if(proc_id == num_procs){
            proc_id = 0;
        }
        else {
            proc_id = proc_id + 1;
        }
    }
    /*
    while tamanho(fila_processos) > 0 do
        programa_atual ← fila_processos[proc_id]
        carregar_programa(programa_atual)

        epc_write(bcp_epc[proc_id]);
        salvar_contexto()
        setbase(proc_id)
        restaurar_contexto()
        run()

        salvar_contexto()
        setbase(0)
        restaurar_contexto()

        motivo ← ler_registrador_causa()
        tratador_de_interrupcao(motivo, processo_atual)

        if tamanho(fila_processos) > 0 then
            proc_id ← (proc_id + 1) mod tamanho(f ila_processos)
            if(proc_id == tamanho(fila_processos){
                proc_id = 0;
            }
            else {
                proc_id = proc_id + 1;
            }
        end if

    end while
    */
}

void multi_tasking(void){
    int prog_id;
    int proc_program;
    int num_procs;
    int proc_id;
    proc_id = 0;
    lcd_display(LCD_NUM_PROCS, 0);
    num_procs = input();

    if(num_procs < 1){
        lcd_display_wait(LCD_ERROR, ERR_INVALID_COUNT);
    }
    else if(num_procs > MAX_PROCS){
        lcd_display_wait(LCD_ERROR, ERR_INVALID_COUNT);
    }
    else{
        while(proc_id < num_procs){
            lcd_display_wait(LCD_ERROR, ERR_INVALID_COUNT);
            prog_id = input();
            proc_program = find_program_slot(prog_id);
            lcd_display_wait(LCD_ERROR, ERR_INVALID_COUNT);
            lcd_display_wait(LCD_PROGRAM_PUSH, prog_id); //mostrar id do processo e o id do programa que ele carrega

            if(proc_program == NO_SLOT){
                lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
            }
            else{
                proc_queue[proc_id] = proc_program;
                bcp_epc[proc_program] = 0;
                proc_id = proc_id + 1;
            }
        }

        setquantum(QUANTUM);
        scheduler(num_procs);
    }
}

void list_programs(void){
    int i;
    int count;
    i = 0;
    count = 0;

    while(i < MAX_PROGRAMS){
        if(progs_hdstatus[i] == 1){
            lcd_display_wait(LCD_LIST_PROGRAM, progs_id[i]);
            count = count + 1;
        }
        i = i + 1;
    }

    lcd_display_wait(LCD_LIST_END, count);
}

void rename_program(void){
    int prog_id;
    int new_program_id;
    int prog_slot;

    lcd_display(LCD_SELECT_PROC, 0);
    prog_id = input();
    prog_slot = find_program_slot(prog_id);

    if(prog_slot == NO_SLOT){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        lcd_display(LCD_RENAME_NEWNAME, prog_id);
        new_program_id = input();

        if(find_program_slot(new_program_id) != NO_SLOT){
            lcd_display_wait(LCD_ERROR, ERR_ID_IN_USE);
        }
        else{
            hd_write(new_program_id, FILE_TABLE_TRACK, prog_slot*FILE_ENTRY_SIZE);
            progs_id[prog_slot] = new_program_id;
            lcd_display_wait(LCD_RENAME_SUCCESS, new_program_id);
        }
    }
}

void delete_program(void){
    int prog_id;
    int prog_slot;

    lcd_display(LCD_SELECT_PROC, 0);
    prog_id = input();
    prog_slot = find_program_slot(prog_id);

    if(prog_slot == NO_SLOT){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        hd_write(0, FILE_TABLE_TRACK, prog_slot*FILE_ENTRY_SIZE + 3);
        progs_hdstatus[prog_slot] = 0;
        lcd_display_wait(LCD_DELETE_SUCCESS, prog_id);
    }
}

void programs_menu(void){
    int option;

    lcd_display(LCD_PROCS_MENU, 0);
    option = input();

    if(option == 1){
        rename_program();
    }
    else if(option == 2){
        delete_program();
    }
    else{
        lcd_display_wait(LCD_ERROR, ERR_INVALID_OPTION);
    }
}

void main(void){
    int option;
    LCD_START = 1; LCD_MENU = 2; LCD_SINGLE_TASKING = 3;
    LCD_MULTI_TASKING = 4; LCD_ERROR = 5; LCD_SELECT_PROC = 6;
    LCD_PROC_FINISHED = 7;
    LCD_LIST_BEGIN = 8; LCD_LIST_PROGRAM = 9; LCD_LIST_END = 10;
    LCD_PROCS_MENU = 11;
    LCD_RENAME_NEWNAME = 12; LCD_RENAME_SUCCESS = 13;
    LCD_DELETE_SUCCESS = 14;
    LCD_NUM_PROCS = 15;
    LCD_PROGRAM_PUSH = 16;
    
    ERR_INVALID_OPTION = 1; ERR_PROG_NOT_FOUND = 2; ERR_ID_IN_USE = 3;
    ERR_INVALID_COUNT = 4;

    FILE_TABLE_TRACK = 2;
    FILE_ENTRY_SIZE = 4;
    USER_PROC_BASE = 1024;
    MAX_PROGRAMS = 10;
    MAX_PROCS = 10;
    QUANTUM = 10;
    NO_SLOT = -1;

    init_os();

    lcd_display_wait(LCD_START, 0);

    while(1 == 1){
        lcd_display(LCD_MENU, 0);
        option = input();

        if(option == 1){
            single_tasking();
        }
        else if(option == 2){
            /* multi_tasking(); */
        }
        else if(option == 3){
            programs_menu();
        }
        else if(option == 4){
            lcd_display_wait(LCD_LIST_BEGIN, 0);
            list_programs();
        }
        else{
            lcd_display_wait(LCD_ERROR, ERR_INVALID_OPTION);
        }
    }
}
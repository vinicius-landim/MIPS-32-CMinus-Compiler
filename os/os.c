int LCD_START;
int LCD_MENU;
int LCD_PROC_RUNNING;
int LCD_MULTI_TASKING;
int LCD_ERROR;
int LCD_SELECT_PROG;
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
int LCD_MTASK_END;
int LCD_MTASK_SELECT_PROC;
int LCD_KERNEL_INPUT;
int LCD_KERNEL_OUTPUT;

int ERR_INVALID_OPTION;
int ERR_PROG_NOT_FOUND;
int ERR_ID_IN_USE;
int ERR_INVALID_COUNT;

int FILE_TABLE_TRACK;
int FILE_ENTRY_SIZE;
int USER_PROC_BASE;

int INTRP_ENDPROG;
int INTRP_QUANTUM;
int INTRP_OUT;
int INTRP_IN;

int MAX_PROGRAMS;
int MAX_PROCS;
int QUANTUM;
int NO_SLOT;

int progs_id[10];
int progs_track[10];
int progs_size[10];
int progs_hdstatus[10];

int bcp_epc[10];
int bcp_base[10];
int bcp_pointer;

int proc_queue[10];
int proc_ready[10];
int num_procs;
int active_procs;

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

void interruption_handler(int intrp_id, int proc_id){
    int out_val;
    int in_val;
    if(intrp_id == INTRP_ENDPROG){
        proc_ready[proc_id] = 0;
        active_procs = active_procs - 1;
    }
    else if(intrp_id == INTRP_QUANTUM){
        bcp_epc[proc_id] = epc_read();
    }
    else if(intrp_id == INTRP_OUT){
        bcp_epc[proc_id] = epc_read();
        out_val = mem_read(bcp_base[proc_id] + 1023); /*posição do $1, reservado para io*/
        lcd_display(LCD_KERNEL_OUTPUT, proc_id);
        output(out_val);
    }
    else if(intrp_id == INTRP_IN){
        bcp_epc[proc_id] = epc_read();
        lcd_display(LCD_KERNEL_INPUT, proc_id);
        in_val = input();
        mem_write(in_val, bcp_base[proc_id] + 1023);
    }
}

int next_proc(int curr){
    int i;
    int k;
    i = curr;
    k = 0;
    while(k < num_procs){
        i = i + 1;
        if(i == num_procs){
            i = 0;
        }
        if(proc_ready[i] == 1){
            return i;
        }
        k = k + 1;
    }
    return NO_SLOT;
}

void scheduler(void){
    int proc_id;
    int curr_prog;
    int queue_size;
    int intrp_id;

    proc_id = 0;
    active_procs = num_procs;

    while(active_procs > 0){
        curr_prog = proc_queue[proc_id];
        load_program(curr_prog);
        lcd_display(LCD_PROC_RUNNING, proc_id);

        epc_write(bcp_epc[proc_id]);
        save_context();
        setbase(bcp_base[proc_id]);
        restore_context();

        runp();

        save_context();
        setbase(0);
        restore_context();

        intrp_id = get_exception_id();
        interruption_handler(intrp_id, proc_id);

        if(active_procs > 0){
            proc_id = next_proc(proc_id);
        }
    }
}

void exec_process(int prog_slot){
    proc_queue[0] = prog_slot;
    proc_ready[0] = 1;
    bcp_epc[0] = 0;
    num_procs = 1;
    setquantum(0);
    scheduler();
}

void single_tasking(void){
    int prog_id;
    int prog_slot;

    lcd_display(LCD_SELECT_PROG, 0);
    prog_id = input();
    prog_slot = find_program_slot(prog_id);

    if(prog_slot == NO_SLOT){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        lcd_display(LCD_PROC_RUNNING, prog_id);
        setquantum(0);
        exec_process(prog_slot);
        lcd_display_wait(LCD_PROC_FINISHED, prog_id);
    }
}


void multi_tasking(void){
    int prog_id;
    int proc_program;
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
            lcd_display(LCD_MTASK_SELECT_PROC, proc_id);
            prog_id = input();
            proc_program = find_program_slot(prog_id);
            
            if(proc_program == NO_SLOT){
                lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
            }
            else{
                lcd_display_wait(LCD_PROGRAM_PUSH, prog_id); /*mostrar id do processo e o id do programa que ele carrega*/
                proc_queue[proc_id] = proc_program;
                proc_ready[proc_id] = 1;
                bcp_epc[proc_id] = 0;
                proc_id = proc_id + 1;
            }
        }

        setquantum(QUANTUM);
        scheduler();
        lcd_display_wait(LCD_MTASK_END, 0);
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

    lcd_display(LCD_SELECT_PROG, 0);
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

    lcd_display(LCD_SELECT_PROG, 0);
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
    LCD_START = 1; LCD_MENU = 2; LCD_PROC_RUNNING = 3;
    LCD_MULTI_TASKING = 4; LCD_ERROR = 5; LCD_SELECT_PROG = 6;
    LCD_PROC_FINISHED = 7;
    LCD_LIST_BEGIN = 8; LCD_LIST_PROGRAM = 9; LCD_LIST_END = 10;
    LCD_PROCS_MENU = 11;
    LCD_RENAME_NEWNAME = 12; LCD_RENAME_SUCCESS = 13;
    LCD_DELETE_SUCCESS = 14;
    LCD_NUM_PROCS = 15;
    LCD_PROGRAM_PUSH = 16;
    LCD_MTASK_END = 17;
    LCD_MTASK_SELECT_PROC = 18;
    LCD_KERNEL_INPUT = 19;
    LCD_KERNEL_OUTPUT = 20;
    
    ERR_INVALID_OPTION = 1; ERR_PROG_NOT_FOUND = 2; ERR_ID_IN_USE = 3;
    ERR_INVALID_COUNT = 4;

    INTRP_ENDPROG = 1; INTRP_QUANTUM = 2; INTRP_OUT = 3; INTRP_IN = 4;

    FILE_TABLE_TRACK = 2;
    FILE_ENTRY_SIZE = 4;
    USER_PROC_BASE = 2048;
    MAX_PROGRAMS = 10;
    MAX_PROCS = 10;
    QUANTUM = 20;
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
            multi_tasking();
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
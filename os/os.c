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

int ERR_INVALID_OPTION;
int ERR_PROG_NOT_FOUND;
int ERR_ID_IN_USE;

int FILE_TABLE_TRACK;
int FILE_ENTRY_SIZE;
int USER_PROC_BASE;

int MAX_PROCS;
int NO_SLOT;
int QUANTUM;

int bcp_epc[10];
int bcp_base[10];

int bcp_proc_id[10];
int bcp_proc_track[10];
int bcp_proc_size[10];
int bcp_proc_hdstatus[10];

int proc_queue[10];
int proc_pointer;

void load_file_table(void){
    int i;
    int j;
    i = 0;
    j = 0;
    while(i<MAX_PROCS){
        bcp_proc_id[i] = hd_read(FILE_TABLE_TRACK, j);
        bcp_proc_track[i] = hd_read(FILE_TABLE_TRACK, j+1);
        bcp_proc_size[i] = hd_read(FILE_TABLE_TRACK, j+2);
        bcp_proc_hdstatus[i] = hd_read(FILE_TABLE_TRACK, j+3);
        i = i+1;
        j = j+FILE_ENTRY_SIZE;
    }
}

void init_bcp_base(void){
    int i;
    i = 0;
    while(i<MAX_PROCS){
        bcp_base[i] = 1024 + i*1024;
        i = i+1;
    }
}

void init_os(void){
    init_bcp_base();
    load_file_table();
}

int find_proc_slot(int proc_id){
    int i;
    i = 0;
    while(i < MAX_PROCS){
        if(bcp_proc_hdstatus[i] == 1){
            if(bcp_proc_id[i] == proc_id){
                return i;
            }
        }
        i = i + 1;
    }
    return NO_SLOT;
}

void load_program(int proc_slot){
    int i;
    int inst;
    int proc_track;
    int proc_size;

    i=0;
    proc_track = bcp_proc_track[proc_slot];
    proc_size = bcp_proc_size[proc_slot];

    while(i<proc_size){
        inst = hd_read(proc_track, i);
        save_inst(inst, USER_PROC_BASE+i);
        i = i+1;
    }
}

void exec_program(int proc_slot){
    load_program(proc_slot);
    save_context();
    setbase(bcp_base[proc_slot]);
    runp();
    setbase(0);
    restore_context();
}

void single_tasking(void){
    int proc_id;
    int proc_slot;

    lcd_display(LCD_SELECT_PROC, 0);
    proc_id = input();
    proc_slot = find_proc_slot(proc_id);

    if(proc_slot == NO_SLOT){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        lcd_display(LCD_SINGLE_TASKING, proc_id);
        exec_program(proc_slot);
        lcd_display_wait(LCD_PROC_FINISHED, proc_id);
    }
}

int is_in_queue(int slot, int size){
    int i;
    i = 0;
    while(i < size){
        if(proc_queue[i] == slot){
            return 1;
        }
        i = i + 1;
    }
    return 0;
}

void multi_tasking(void){
    int proc_id;
    int proc_slot;
    int num_procs;
    int i;
    i=0;
    num_procs = input();

    if(num_procs < 1){
        //lcd_display_wait(LCD_ERROR, ERR_INVALID_COUNT);
    }
    else if(num_procs > MAX_PROCS){
        //lcd_display_wait(LCD_ERROR, ERR_INVALID_COUNT);
    }
    else{
        while(i < num_procs){
            proc_id = input();
            proc_slot = find_proc_slot(proc_id);

            if(proc_slot == NO_SLOT){
                lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
            }
            else if(is_in_queue(proc_slot, i) == 1){
                //lcd_display_wait(LCD_ERROR, ERR_PROC_REPEATED);
            }
            else{
                proc_queue[i] = proc_slot;
                bcp_epc[proc_slot] = 0;
                i = i + 1;
            }
        }

        setquantum(QUANTUM);
        scheduling();
    }
}

void list_processes(void){
    int i;
    int count;
    i = 0;
    count = 0;

    while(i < MAX_PROCS){
        if(bcp_proc_hdstatus[i] == 1){
            lcd_display_wait(LCD_LIST_PROGRAM, bcp_proc_id[i]);
            count = count + 1;
        }
        i = i + 1;
    }

    lcd_display_wait(LCD_LIST_END, count);
}

void rename_process(void){
    int proc_id;
    int new_proc_id;
    int proc_slot;

    lcd_display(LCD_SELECT_PROC, 0);
    proc_id = input();
    proc_slot = find_proc_slot(proc_id);

    if(proc_slot == NO_SLOT){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        lcd_display(LCD_RENAME_NEWNAME, proc_id);
        new_proc_id = input();

        if(find_proc_slot(new_proc_id) != NO_SLOT){
            lcd_display_wait(LCD_ERROR, ERR_ID_IN_USE);
        }
        else{
            hd_write(new_proc_id, FILE_TABLE_TRACK, proc_slot*FILE_ENTRY_SIZE);
            bcp_proc_id[proc_slot] = new_proc_id;
            lcd_display_wait(LCD_RENAME_SUCCESS, new_proc_id);
        }
    }
}

void delete_process(void){
    int proc_id;
    int proc_slot;

    lcd_display(LCD_SELECT_PROC, 0);
    proc_id = input();
    proc_slot = find_proc_slot(proc_id);

    if(proc_slot == NO_SLOT){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        hd_write(0, FILE_TABLE_TRACK, proc_slot*FILE_ENTRY_SIZE + 3);
        bcp_proc_hdstatus[proc_slot] = 0;
        lcd_display_wait(LCD_DELETE_SUCCESS, proc_id);
    }
}

void programs_menu(void){
    int option;

    lcd_display(LCD_PROCS_MENU, 0);
    option = input();

    if(option == 1){
        rename_process();
    }
    else if(option == 2){
        delete_process();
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

    ERR_INVALID_OPTION = 1; ERR_PROG_NOT_FOUND = 2; ERR_ID_IN_USE = 3;

    FILE_TABLE_TRACK = 2;
    FILE_ENTRY_SIZE = 4;
    USER_PROC_BASE = 1024;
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
            list_processes();
        }
        else{
            lcd_display_wait(LCD_ERROR, ERR_INVALID_OPTION);
        }
    }
}
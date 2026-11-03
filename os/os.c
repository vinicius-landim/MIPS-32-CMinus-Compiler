int LCD_START;
int LCD_MENU;
int LCD_SINGLE_TASKING;
int LCD_MULTI_TASKING;
int LCD_ERROR;
int LCD_SELECT_PROC;
int LCD_SELECT_PROGRAM; 
int LCD_SELECT_PROC_COUNT;
int LCD_PROC_FINISHED;
int LCD_LIST_BEGIN;
int LCD_LIST_PROGRAM;
int LCD_LIST_END;

int ERR_PROG_NOT_FOUND;
int ERR_INVALID_COUNT;
int ERR_INVALID_OPTION;

int FILE_TABLE_TRACK;
int USER_PROC_BASE;

int NUM_PROCS;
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
    while(i<NUM_PROCS){
        /*
        varrer tabela de arquivos obtendo as informações para o bcp
        */
       bcp_proc_id[i] = hd_read(FILE_TABLE_TRACK, j); 
       bcp_proc_track[i] = hd_read(FILE_TABLE_TRACK, j+1);
       bcp_proc_size[i] = hd_read(FILE_TABLE_TRACK, j+2);
       bcp_proc_hdstatus[i] = hd_read(FILE_TABLE_TRACK, j+3);
       i = i+1;
       j = j+4;
    }
}

void init_bcp_base(void){
    int i;
    i = 0;
    while(i<NUM_PROCS){
        bcp_base[i] = (1024)+i*1024;
        i = i+1;
    }
}

void init_os(void){
    init_bcp_base();
    load_file_table();
}

void load_program(int proc_id){
    int i;
    int inst;
    int proc_track;
    int proc_size;

    i=0;
    proc_track = bcp_proc_track[proc_id];
    proc_size = bcp_proc_size[proc_id];
    
    while(i<proc_size){
        inst = hd_read(proc_track, i);
        save_inst(inst, USER_PROC_BASE+i);
        i = i+1;
    }
}

int proc_exists(int proc_id){
    int i;
    i = 0;
    while(i<NUM_PROCS){
        if(bcp_proc_id[i] == proc_id){
            return 1;
        }
        i = i+1;
    }
    return 0;
}

void exec_program(int proc_id){
    load_program(proc_id);
    save_context();
    setbase(bcp_base[proc_id]);
    runp();
    setbase(0);
    restore_context();    
}

void single_tasking(void){
    int proc;

    lcd_display(LCD_SELECT_PROC, 0);
    proc = input();

    if(proc_exists(proc) == 0){
        lcd_display_wait(LCD_ERROR, ERR_PROG_NOT_FOUND);
    }
    else{
        lcd_display(LCD_SINGLE_TASKING, proc);
        exec_program(proc);
        lcd_display_wait(LCD_PROC_FINISHED, proc);
    }
}

void list_programs(void){
    int i;
    int count;
    i = 0;
    count = 0;

    while(i < NUM_PROCS){
        if(bcp_proc_hdstatus[i] == 1){
            lcd_display_wait(LCD_LIST_PROGRAM, bcp_proc_id[i]);
            count = count + 1;
        }
        i = i + 1;
    }

    lcd_display_wait(LCD_LIST_END, count);
}

void main(void){
    int menu_sel;
    int proc_sel;
    int i;
    i=0;
    /*declaracoes LCD*/
    LCD_START = 1; LCD_MENU = 2; LCD_SINGLE_TASKING = 3;
    LCD_MULTI_TASKING = 4; LCD_ERROR = 5; LCD_SELECT_PROC = 6;
    LCD_SELECT_PROGRAM = 7; LCD_SELECT_PROC_COUNT = 8;
    LCD_PROC_FINISHED = 9;
    LCD_LIST_BEGIN = 10; LCD_LIST_PROGRAM = 11; LCD_LIST_END = 12;


    ERR_PROG_NOT_FOUND = 1; ERR_INVALID_COUNT = 2; ERR_INVALID_OPTION = 3;


    /*declaracoes sistema*/
    FILE_TABLE_TRACK = 2;
    USER_PROC_BASE = 1024;
    NUM_PROCS = 10;

    init_os();

    lcd_display_wait(LCD_START, 0);

    while(1 == 1)
    {
        lcd_display(LCD_MENU, 0);
        menu_sel = input();

        if(menu_sel == 1){
            lcd_display(LCD_SINGLE_TASKING, 0);
            single_tasking();
        }

        else if(menu_sel == 2){
            lcd_display(LCD_MULTI_TASKING, 0);
            /*multitasking()*/
        }

        else if(menu_sel == 3){
            /*program_actions() -> rename, delete, write*/
        }
        
        else if(menu_sel == 4){
            lcd_display_wait(LCD_LIST_BEGIN, 0);
            list_programs();
        }

        else{
            lcd_display_wait(LCD_ERROR, 0);
        }
    }
}
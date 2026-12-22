#include <stdint.h>
volatile unsigned short *vga = (unsigned short *)0xB8000;
char buf;
uint16_t cursor = 0;
uint16_t cursorY = 0;
uint8_t input = 0;
uint8_t inputD = 0;
uint8_t prestate = 0;
uint8_t extendedInput = 0;
uint8_t commandDone;
uint32_t lower_ram;
uint32_t upper_ram;
uint8_t textY = 0;
char text[81];
/*
I/O
###########################
###########################   Note: on x86 computers often have a seperate 64kb io space which is accessed by inb and outb trough a register as far as i know
###########################   [8bit]   [8bit] <--- ah + al = ax  [16bit] <---- eax is Extended ax;
###########################     al       ah
*/
static const char scancode_map[] = "\0\0" "1234567890-=" "\b\t" "qwertyuiop[]" "\n\0" "asdfghjkl;'`" "\0\\" "zxcvbnm,./" "\0*\0 ";

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    asm volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

uint8_t readRtcSec(void){
    uint8_t result;
    asm volatile(
        "mov $0x00, %%al \n"
        "outb %%al, $0x70 \n"
        "inb $0x71, %%al"
        : "=a"(result)
    );
    return (result & 0x0F) + ((result >> 4) * 10);
}

uint8_t readRtcMin(void){
    uint8_t result;
    asm volatile(
        "mov $0x02, %%al \n"
        "outb %%al, $0x70 \n"
        "inb $0x71, %%al"
        : "=a"(result)
    );
    return (result & 0x0F) + ((result >> 4) * 10);
}

uint8_t readRtcHour(void){
    uint8_t result;
    asm volatile(
        "mov $0x04, %%al \n"
        "outb %%al, $0x70 \n"
        "inb $0x71, %%al"
        : "=a"(result)
    );
    return (result & 0x0F) + ((result >> 4) * 10);
}

uint8_t readScancode(void) {
    if (inb(0x64) & 1){// if a key event is ready
        return inb(0x60);// read it 
    }   
    return 0;  
}

/*
OUTPUT
###########################
###########################
###########################
###########################
*/

void clearText(void){
    for(int i = 0;i < 25*80; i++){
        vga[i]=0;
    }
}

void printNum(uint32_t n, short x, short y,uint8_t color) {
    char buf[11];
    int i = 10;
    buf[i] = 0;
    do {
        buf[--i] = '0' + (n % 10);
        n /= 10;
    } while (n);
    printVga(&buf[i], x, y, color);
}


void printVga(char s[80],short x, short y,uint8_t bg){
    for(int i = 0;s[i]; i++){
        if(i+ y*80+x >= 25 * 80){
            return;
        }
        vga[i+ y*80+x] = (unsigned short)s[i] | (bg << 12) | 0x0F00;
    }
     
}

void displayInput(int x , int y){
    printVga("_",cursor+x,y,0);
    commandDone=0;
    if (inb(0x64) & 1){

        if(extendedInput==1){
            extendedInput = 0;
            inputD = inb(0x60);
            if(inputD==0x53){
                if(cursor>0){
                    cursor--;
                    vga[y*80+cursor+x] = 0;
                    vga[y*80+cursor+x+1] = 0;
                }
            }else if(inputD == 0x9C){
                for(int i = 0;i<80;i++){
                    text[i] = 0;
                }
                for(int i = 0;i<80;i++){
                    text[i] = vga[y*80+i+x];
                }
                commandDone = 1;
            }
        }
        else if (prestate == 0){// if a key event is ready

        inputD = inb(0x60);// read it
        buf=scancode_map[inputD];

        if(inputD == 0xE0 || inputD == 0x1C){
            extendedInput = 1;
            return;
        }else{
           vga[y*80+cursor+x] = (unsigned short)buf | 0x0F00;

           if(cursor < 80){
                cursor++;
            }
           prestate = 1; 
        }
        }
        else if (prestate == 1){   // key is held, wait for its release
        if (inb(0x60) & 0x80){
            prestate = 0;// release code (bit 7 set)
        }          
    }
}
}
/*
KERNEL
###########################
###########################
###########################
###########################
*/

void kernel_main(uint32_t magic, uint32_t *mbi) {
    clearText();
    __asm__ volatile (
    "movw $0x3D4, %%dx\n\t"
    "movb $0x0A, %%al\n\t"
    "outb %%al, %%dx\n\t"      // select register
    "incw %%dx\n\t"            // 0x3D5
    "movb $0x20, %%al\n\t"
    "outb %%al, %%dx"          // hide cursor
    : : : "eax", "edx"
    );
    for(short i = 0;i<80;i++){
        vga[0*80+i]= (4 << 12);
    }
    printVga("Welcome to Simple-Os",0,0,4);
    lower_ram = mbi[1];
    upper_ram = mbi[2];
    printVga("Ram Start:",0,1,0);
    printNum(lower_ram,11,1,0);
    printVga("kb",20,1,0);

    printVga("Ram End:",0,2,0);
    printNum(upper_ram,11,2,0);
    printVga("kb",20,2,0);
    printVga("Type <commands> for a list of commands.",0,4,0);
while(1){
    printVga("/:",0,6,4);
    /*for(short i = 70;i<80;i++){
        vga[0*80+i]= (4 << 12);
    }*/
    printVga("Welcome to Simple-Os",0,0,4);


    if(readRtcSec()<10){
        printNum(readRtcSec(),70,0,4);
        printVga(" ",71,0,4);
    }else{
        printNum(readRtcSec(),70,0,4);
    }

    printVga(":",72,0,4);

    if(readRtcMin()<10){
        printNum(readRtcMin(),73,0,4);
        printVga(" ",74,0,4);
    }else{
        printNum(readRtcMin(),73,0,4);
    }

    printVga(":",75,0,4);

    if(readRtcHour()<10){
        printNum(readRtcHour(),76,0,4);
        printVga(" ",77,0,4);
    }else{
        printNum(readRtcHour(),76,0,4);
    }

    displayInput(2,6);

    if(commandDone==1){
        textY = 8;
        for(short i = 0;i<(25-textY)*80;i++){
        vga[textY*80+i]= 0;
        }
        if(text[0]=='i',text[1]=='n',text[2]=='f',text[3]=='o'){
            printVga("SimpleOS v.0.1",0,textY,0);
        }
        else if(text[0]=='c',text[1]=='o',text[2]=='m',text[3]=='m',text[4]=='a',text[5]=='n',text[6]=='d',text[7]=='s'){
            printVga("List of commands: ",0,textY,0);
            printVga("-info",1,textY+1,0);
        }
        else{
            printVga("Command not found.",0,textY,0);
        }
    }
}
}
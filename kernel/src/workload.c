#include <kernel/workload.h>
#include <string.h>
enum kernel_workload workload_select(const char* command,size_t capacity) {
    if(!command) return WORKLOAD_TORUS;
    size_t length=0;
    while(length<capacity && command[length]) ++length;
    if(length==capacity) return WORKLOAD_TORUS;
    bool seen=false;enum kernel_workload selected=WORKLOAD_TORUS;
    for(size_t i=0;i<length;) {
        while(i<length && (command[i]==' ' || command[i]=='\t')) ++i;
        size_t begin=i;
        while(i<length && command[i]!=' ' && command[i]!='\t') ++i;
        size_t n=i-begin;
        if(n>=9 && memcmp(command+begin,"workload=",9)==0) {
            if(seen) return WORKLOAD_TORUS;
            seen=true;
            if(n==17 && memcmp(command+begin+9,"terminal",8)==0) selected=WORKLOAD_TERMINAL;
            else if(n==17 && memcmp(command+begin+9,"keyboard",8)==0) selected=WORKLOAD_KEYBOARD;
        }
    }
    return selected;
}

bool workload_terminal_requested(const char* command,size_t capacity) {
    return workload_select(command,capacity)==WORKLOAD_TERMINAL;
}

#include <kernel/workload.h>
#include <string.h>
bool workload_terminal_requested(const char* command,size_t capacity) {
    if(!command) return false;
    size_t length=0;
    while(length<capacity && command[length]) ++length;
    if(length==capacity) return false;
    bool seen=false,terminal=false;
    for(size_t i=0;i<length;) {
        while(i<length && (command[i]==' ' || command[i]=='\t')) ++i;
        size_t begin=i;
        while(i<length && command[i]!=' ' && command[i]!='\t') ++i;
        size_t n=i-begin;
        if(n>=9 && memcmp(command+begin,"workload=",9)==0) {
            if(seen) return false;
            seen=true;
            terminal=n==17 && memcmp(command+begin+9,"terminal",8)==0;
        }
    }
    return terminal;
}

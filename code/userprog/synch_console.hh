#ifndef NACHOS_USERPROG_SYNCH_CONSOLE__HH
#define NACHOS_USERPROG_SYNCH_CONSOLE__HH

#include "machine/console.hh"

class Semaphore;

class SynchConsole {
public:

    SynchConsole(const char *in, const char *out);

    ~SynchConsole();

    void Read(char *data, int size);
    void Write(const char *data, int size);
    
    Semaphore *readAvail;
    Semaphore *writeDone;

private:
    Console *console;
};

#endif
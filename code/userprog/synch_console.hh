#ifndef NACHOS_USERPROG_SYNCH_CONSOLE__HH
#define NACHOS_USERPROG_SYNCH_CONSOLE__HH

#include "machine/console.hh"

class Semaphore;
class Lock;

class SynchConsole {
public:

    SynchConsole();

    ~SynchConsole();

    char Read();
    void Write(char c);
    
    Semaphore *readAvail;
    Semaphore *writeDone;
    Lock *readLock;
    Lock *writeLock;

private:
    Console *console;
};

#endif
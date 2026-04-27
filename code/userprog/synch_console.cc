#include "synch_console.hh"
#include "threads/semaphore.hh"
#include "threads/lock.hh"


static void
ReadAvail(void *arg)
{
    ASSERT(arg!=nullptr);
    ((SynchConsole*)arg)->readAvail->V();
}

static void
WriteDone(void *arg)
{
    ASSERT(arg!=nullptr);
    ((SynchConsole*)arg)->writeDone->V();
}

SynchConsole::SynchConsole() {
    readAvail = new Semaphore("read avail", 0);
    writeDone = new Semaphore("write done", 0);
    console   = new Console(nullptr, nullptr, ReadAvail, WriteDone, this);
    readLock  = new Lock("read lock");
    writeLock = new Lock("write lock");             
}

SynchConsole::~SynchConsole() {
    delete console;
    delete readAvail;
    delete writeDone;
    delete readLock;
    delete writeLock;
}

char 
SynchConsole::Read() {
    readLock->Acquire();
    readAvail->P();        // Wait for character to arrive.
    char c = console->GetChar();
    readLock->Release();
    return c;
}

void
SynchConsole::Write(char c) {
    writeLock->Acquire();
    console->PutChar(c);
    writeDone->P();        // Wait for write to finish.
    writeLock->Release();
}

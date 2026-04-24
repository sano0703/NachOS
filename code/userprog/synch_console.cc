#include "synch_console.hh"
#include "threads/semaphore.hh"

static void
ReadAvail(void *arg)
{
    ((SynchConsole*)arg)->readAvail->V();
}

static void
WriteDone(void *arg)
{
    ((SynchConsole*)arg)->writeDone->V();
}

SynchConsole::SynchConsole(const char *in, const char *out) {
    readAvail = new Semaphore("read avail", 0);
    writeDone = new Semaphore("write done", 0);
    console   = new Console(in, out, ReadAvail, WriteDone, this);
}

SynchConsole::~SynchConsole() {
    delete console;
    delete readAvail;
    delete writeDone;
}

void 
SynchConsole::Read(char *data, int size) {
    for (int i = 0; i < size; i++) {
        readAvail->P();        // Wait for character to arrive.
        data[i] = console->GetChar();
    }
}

void
SynchConsole::Write(const char *data, int size) {
    for (int i = 0; i < size; i++) {
        console->PutChar(data[i]);
        writeDone->P();        // Wait for write to finish.
    }
}

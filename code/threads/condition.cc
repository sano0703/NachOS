/// Routines for synchronizing threads.
///
/// The implementation for this primitive does not come with base Nachos.
/// It is left to the student.
///
/// When implementing this module, keep in mind that any implementation of a
/// synchronization routine needs some primitive atomic operation.  The
/// semaphore implementation, for example, disables interrupts in order to
/// achieve this; another way could be leveraging an already existing
/// primitive.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "condition.hh"


/// Dummy functions -- so we can compile our later assignments.
///

Condition::Condition(const char *debugName, Lock *conditionLock)
{
    waiters = 0;
    name = debugName;
    m = conditionLock;
    s = new Semaphore("s", 0);
    x = new Lock("x");
    h = new Semaphore("h", 0);
}

Condition::~Condition()
{
    delete s;
    delete x;
    delete h;
}

const char *
Condition::GetName() const
{
    return name;
}

void
Condition::Wait()
{
    ASSERT(m->IsHeldByCurrentThread());
    x->Acquire();
    waiters++;
    x->Release();
    m->Release();
    s->P();
    h->V();
    m->Acquire();
}

void
Condition::Signal()
{
    x->Acquire();
    if(waiters>0) {
        waiters--;
        s->V();
        h->P();
    }
    x->Release();
}

void
Condition::Broadcast()
{
    x->Acquire();
    for(int i=0; i < waiters; i++) s->V();
    while (waiters>0) {
        waiters--;
        h->P();
    }
    x->Release();
}
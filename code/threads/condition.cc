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

    name = debugName;
    lock = conditionLock;
    sem_list = new SynchList<Semaphore>();
}

Condition::~Condition()
{
    delete sem_list;
}

const char *
Condition::GetName() const
{
    return name;
}

void
Condition::Wait()
{
    ASSERT(lock->IsHeldByCurrentThread);

    Semaphore sem_wait = Semaphore("Semaphore Wait", 0);
    sem_list->Append(sem_wait);
    lock->Release();
    sem_wait.P();
    lock->Acquire();
}

void
Condition::Signal()
{
    ASSERT(lock->IsHeldByCurrentThread); // preg si es necesario
    Semaphore sem_wait = sem_list->Pop(); // chequear si puede quedar esperando a que haya al menos 1 en la lista
    // deadlock detectado, if?
    sem_wait.V();
}

void
Condition::Broadcast()
{
    // implementar isEMpty para synchlist.
    while()
}
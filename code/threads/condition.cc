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
#include "system.hh"


/// Dummy functions -- so we can compile our later assignments.
///

Condition::Condition(const char *debugName, Lock *conditionLock)
{
    name = debugName;
    lock = conditionLock;
    semaphores = new List<Semaphore*>();
    semaphores_lock = new Lock("semaphores_lock");
}

Condition::~Condition()
{
    ASSERT(semaphores->IsEmpty());
    delete semaphores;
    delete semaphores_lock;
}

const char *
Condition::GetName() const
{
    return name;
}

void
Condition::Wait()
{
    ASSERT(lock->IsHeldByCurrentThread());
    Semaphore *sem = new Semaphore("", 0);
    semaphores_lock->Acquire();
    semaphores->Append(sem);
    semaphores_lock->Release();
    DEBUG('s', "thread %s waiting for condition %s\n", currentThread->GetName(), name);
    lock->Release();
    sem->P();
    DEBUG('s', "thread %s receive signal for condition %s\n", currentThread->GetName(), name);
    lock->Acquire();
    delete sem;
}

void
Condition::Signal()
{
	ASSERT(lock->IsHeldByCurrentThread());
	semaphores_lock->Acquire();
	Semaphore *sem = semaphores->Pop();
	semaphores_lock->Release();
    DEBUG('s', "thread %s sending signal for condition %s\n", currentThread->GetName(), name);
	if (sem == nullptr) return;
	sem->V();
}

void
Condition::Broadcast()
{
	ASSERT(lock->IsHeldByCurrentThread());
	Semaphore *sem;
	semaphores_lock->Acquire();
    DEBUG('s', "thread %s sending broadcast for condition %s\n", currentThread->GetName(), name);
	while ((sem = semaphores->Pop()) != nullptr) {
		sem->V();
	}
	semaphores_lock->Release();

}

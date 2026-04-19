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


#include "lock.hh"
#include "system.hh"
#include <vector>

// La solucion a la inversion de prioridades se debe solucionar aqui y no en semaforos. 
// Esto se debe a que los semaforos no solo estan asociados a la proteccion de recursos 
// compartidos. Podemos implementar barreras o canales con semaforos y en
// estos casos no hace falta llevar a cabo una herencia de prioridades a un thread que se
// bloquea en uno de estos, ya que no se produce una inversion de prioridades, pues no se 
// esta bloqueando un recurso compartido.

/// Dummy functions -- so we can compile our later assignments.

Lock::Lock(const char *debugName)
{
    name = debugName;
    sem_lock = new Semaphore(debugName, 1);
    current_locking_thread = nullptr;
}

Lock::~Lock()
{
    ASSERT(current_locking_thread == nullptr);
    delete sem_lock;
}

const char *
Lock::GetName() const
{
    return name;
}

void
Lock::Acquire()
{
    ASSERT(!IsHeldByCurrentThread());
    DEBUG('s', "thread %s is trying to acquire lock name: %s\n", currentThread->GetName(), name);
    currentThread->SetLock_To_Try_To_Take(this);
    sem_lock->P();
    currentThread->SetLock_To_Try_To_Take(nullptr);
    DEBUG('s', "thread %s acquire lock name: %s\n", currentThread->GetName(), name);
    current_locking_thread = currentThread;
}

void
Lock::Release()
{
    ASSERT(IsHeldByCurrentThread());
    current_locking_thread = nullptr;
    DEBUG('s', "thread %s release lock name: %s\n", currentThread->GetName(), name);
    currentThread->GetBlockeds_Threads_With_Highest_Priority_Sem()->P();
    int priority_to_restore = currentThread->GetOriginalPriority(); // si no hay mas threads bloqueados en otros locks, restauro la prioridad original

    while (true) {
        Thread *blocked_thread = currentThread->GetBlockeds_Threads_With_Highest_Priority()->SortedPop(nullptr);
        if (!blocked_thread) break;
        if (blocked_thread->GetLock_To_Try_To_Take() != this) {
            priority_to_restore = blocked_thread->GetPriority(); // original no? porque este thread puede estar tomando otro lock tmb (le pueden cambiar su prioridad, ver que pasa)
            currentThread->GetBlockeds_Threads_With_Highest_Priority()->SortedInsert(blocked_thread, blocked_thread->GetPriority()); // devuelvo el thread a la lista (no es de este lock)
            break;
        }
    }

    // Saco los threads bloqueados en este lock que quedaron en la lista

    std::vector<Thread*> threads_to_preserve;
    Thread *thread_poped = nullptr;
    while (thread_poped = currentThread->GetBlockeds_Threads_With_Highest_Priority()->SortedPop(nullptr)) {
        if (thread_poped->GetLock_To_Try_To_Take() != this) threads_to_preserve.push_back(thread_poped);
    }

    // Restauro los threads que no estaban bloqueados en este lock

    for (int i = 0; i < threads_to_preserve.size(); i++) {
        currentThread->GetBlockeds_Threads_With_Highest_Priority()->SortedInsert(threads_to_preserve.at(i), threads_to_preserve.at(i)->GetPriority());
    }
    
    currentThread->GetBlockeds_Threads_With_Highest_Priority_Sem()->V();
    sem_lock->V();
    currentThread->SetPriority(priority_to_restore);
}

bool
Lock::IsHeldByCurrentThread() const
{
    return current_locking_thread == currentThread;
}

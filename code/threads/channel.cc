/// Routines for synchronizing threads.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "channel.hh"
#include "system.hh"
#include <string.h>

/// Dummy functions -- so we can compile our later assignments.

Channel::Channel(const char *debugName)
{
    sem_receivers = new Semaphore("sem_receivers", 0);
    sem_senders = new Semaphore("sem_senders", 0);
    sending = new Semaphore("sending", 1);
    ack = nullptr;
    message = new int[1];
    name = debugName;
}

Channel::~Channel()
{
    delete sem_receivers;
    delete sem_senders;
    delete sending;
    delete [] message;
}

const char *
Channel::GetName() const
{
    return name;
}

void
Channel::Send(int _message){
    sem_senders->P();
    sending->P();
    *message = _message;
    Semaphore *temp_ack = new Semaphore("", 0);
    ack = temp_ack;
    sem_receivers->V();
    temp_ack->P();
    delete temp_ack;
}

void
Channel::Receive(int *_message){
    sem_senders->V();
    sem_receivers->P();
    *_message = *message;
    ASSERT(ack != nullptr);
    ack->V();
    ack = nullptr;
    sending->V();
}

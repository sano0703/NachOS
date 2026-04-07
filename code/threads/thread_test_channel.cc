/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2007-2009 Universidad de Las Palmas de Gran Canaria.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "system.hh"
#include <stdlib.h>
#include <time.h>
#include "lock.hh"
#include <stdio.h>
#include <string.h>
#include "channel.hh"

const int num_receivers = 4;
const int num_senders = 4;
const int num_threads = num_receivers + num_senders;
Channel *Canal;
Lock *printfLock;

void Enviar(void *_name) 
{
    int message = (rand() % 100) + 1;
    
    printfLock->Acquire();
    printf("%s: Ready to send message: [%d] (Waiting for receiver...)\n", currentThread->GetName(), message);
    printfLock->Release();

    Canal->Send(message);
    
    printfLock->Acquire();
    printf("%s: message: [%d] sent and confirmed (ACK received).\n", currentThread->GetName(), message);
    printfLock->Release();
}

void Recibir(void *_name) 
{
    int message_received;
    
    printfLock->Acquire();
    printf("%s: Blocked waiting for message...\n", currentThread->GetName());
    printfLock->Release();
    
    Canal->Receive(&message_received);
    
    printfLock->Acquire();
    printf("%s: message: [%d] succesfully obtained .\n", currentThread->GetName(), message_received);
    printfLock->Release();
}




void
ThreadTestChannel()
{
    srand(time(NULL));
    Canal = new Channel("TestChannel");
    printfLock = new Lock("Console Lock");

    
    char receivers_names[num_receivers][20];
    char senders_names[num_senders][20]; 
    Thread *threads[num_threads];
    int j=0;
    
    for (int i = 0; i < num_receivers; i++, j++) {
        sprintf(receivers_names[i], "Receiver %d", i);
        threads[j] = new Thread(receivers_names[i], true);
        threads[j]->Fork(Recibir, NULL);
    }

    for (int i = 0; i < num_senders; i++, j++) {
        sprintf(senders_names[i], "Sender %d", i);
        threads[j] = new Thread(senders_names[i], true);
        threads[j]->Fork(Enviar, NULL);
    }



    for (int i = 0; i < num_threads; i++){
        threads[i]->Join();
    }

    delete Canal;
    delete printfLock;
   
    printf("Test finished\n");
}

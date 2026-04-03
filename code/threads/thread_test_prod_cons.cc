/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2007-2009 Universidad de Las Palmas de Gran Canaria.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "thread_test_prod_cons.hh"
#include "system.hh"
#include "condition.hh"
#include "lock.hh"
#include <stdio.h>
#include <string.h>

const int num_prod = 1;
const int num_cons = 1;
const char *prod_names[num_prod] = { "prod_1" };
const char *cons_names[num_cons] = { "cons_1" };
bool prodiDone[num_prod];
bool consiDone[num_cons];
int total_items = 1000;
Lock lock = Lock("thread_test_prod_cons_lock");
Condition no_full = Condition("cond_no_full", &lock);
Condition no_empty = Condition("cond_no_empty", &lock);
int ultimo = -1;
const int size = 3;
int buffer[size];


void consumers(void *_name) {
	for(int i = 1; i <= total_items / num_cons; i++) {
		lock.Acquire();
        while (ultimo < 0)
        {
            printf("Consumidor esperando (buffer vacio)\n");
            no_empty.Wait();
        }
        printf("Consumidor consume: %d en %d\n", buffer[ultimo] , ultimo);
        ultimo--;
        no_full.Signal();
        lock.Release();
	}

    for (int i = 0; i < num_cons; i++) {

        char thread_name[1024];
        sprintf(thread_name, "cons_%d", i+1);

        if (strcmp(currentThread->GetName(),thread_name) == 0) {
            consiDone[i] = true;
        }

    }
}

void producers(void *_name) {

    for (int i = 1; i <= total_items / num_prod; i++) {

        lock.Acquire();

        while (ultimo >= size-1) {
            printf("Productor esperando (buffer lleno)\n");
            no_full.Wait();
        }

        buffer[ultimo+1] = i;
        ultimo++;

        printf("Productor: produje %d\n", i);

        no_empty.Signal();

        lock.Release();

    }

    for (int i = 0; i < num_prod; i++) {

        char thread_name[1024];
        sprintf(thread_name, "prod_%d", i+1);

        if (strcmp(currentThread->GetName(),thread_name) == 0) {
            prodiDone[i] = true;
        }

    }

}

void
ThreadTestProdCons()
{

    for (int i = 0; i < num_prod; i++) {
        prodiDone[i] = false;
        Thread *newThread = new Thread(prod_names[i], false);
        newThread->Fork(producers, NULL);
    }

    //the "main" thread also executes the same function

    for (int i = 0; i < num_cons; i++) {
        consiDone[i] = false;
        Thread *newThread = new Thread(cons_names[i], false);
        newThread->Fork(consumers, NULL);
    }

    bool all_threads_finish = false;
    while (!all_threads_finish) {

        all_threads_finish = true;

        for (int i = 0; i < num_prod; i++) {

            if (!prodiDone[i]) {
                all_threads_finish = false;
                currentThread->Yield();
                break; 
            }

        }

        for (int i = 0; i < num_cons; i++) {

            if (!consiDone[i]) {
                all_threads_finish = false;
                currentThread->Yield();
                break; 
            }

        }

    }
    printf("Test finished\n");

}

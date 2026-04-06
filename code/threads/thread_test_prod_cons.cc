/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2007-2009 Universidad de Las Palmas de Gran Canaria.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "thread_test_prod_cons.hh"
#include "system.hh"
#include "condition.hh"
#include <stdio.h>
#include <string.h>

const int num_prod = 1;
const int num_cons = 1;
const int num_threads = num_cons + num_prod;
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
            printf("%s esperando (buffer vacio)\n", currentThread->GetName());
            no_empty.Wait();
        }
        printf("%s consume: %d en %d\n", currentThread->GetName(), buffer[ultimo] , ultimo);
        ultimo--;
        no_full.Signal();
        lock.Release();
	}
}

void producers(void *_name) {

    for (int i = 1; i <= total_items / num_prod; i++) {

        lock.Acquire();

        while (ultimo >= size-1) {
            printf("%s esperando (buffer lleno)\n", currentThread->GetName());
            no_full.Wait();
        }

        buffer[ultimo+1] = i;
        ultimo++;

        printf("%s: produje %d\n", currentThread->GetName(), i);

        no_empty.Signal();

        lock.Release();

    }
}

void
ThreadTestProdCons()
{
    char prod_names[num_prod][20];
    char cons_names[num_cons][20]; 
    Thread *threads[num_threads];
    int j=0;

    for (int i = 0; i < num_prod; i++, j++) {
        sprintf(prod_names[i], "Producer %d", i);
        threads[j] = new Thread(prod_names[i], true);
        threads[j]->Fork(producers, NULL);
    }

    //the "main" thread also executes the same function

    for (int i = 0; i < num_cons; i++, j++) {
        sprintf(cons_names[i], "Consumer %d", i);
        threads[j] = new Thread(cons_names[i], true);
        threads[j]->Fork(consumers, NULL);
    }

    for (int i = 0; i < num_threads; i++){
        threads[i]->Join();
    }
    printf("Test finished\n");

}

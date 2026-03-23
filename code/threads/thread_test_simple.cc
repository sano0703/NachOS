/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2007-2009 Universidad de Las Palmas de Gran Canaria.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "thread_test_simple.hh"
#include "system.hh"

#include <stdio.h>
#include <string.h>
#ifdef SEMAPHORE_TEST
#include "semaphore.hh"
#endif
#include "lib/utility.hh"

/// Loop 10 times, yielding the CPU to another ready thread each iteration.
///
/// * `name` points to a string with a thread name, just for debugging
///   purposes.

// Number of threads that will be tested (without main thread)
const int num_threads = 4;
const char *threads_names[num_threads] = { "1nd", "2nd", "3nd", "4nd" };
bool threadiDone[num_threads];

#ifdef SEMAPHORE_TEST

Semaphore sem = Semaphore("thread_test_simple_semaphore", 3);

#endif

void
SimpleThread(void *name_)
{

    // If the lines dealing with interrupts are commented, the code will
    // behave incorrectly, because printf execution may cause race
    // conditions.

    #ifdef SEMAPHORE_TEST

    char msg[1024];

    sprintf(msg, "thread %s executes P()\n", currentThread->GetName());

    DEBUG('5', msg);

    sem.P();

    #endif

    for (unsigned num = 0; num < 10; num++) {
        printf("*** Thread `%s` is running: iteration %u\n", currentThread->GetName(), num);
        currentThread->Yield();
    }

    #ifdef SEMAPHORE_TEST

    sprintf(msg, "thread %s executes V()\n", currentThread->GetName());

    DEBUG('5', msg);

    sem.V();

    #endif

    for (int i = 0; i < num_threads; i++) {

        char thread_name[1024];
        sprintf(thread_name, "%dnd", i+1);

        if (strcmp(currentThread->GetName(),thread_name) == 0) {
	        threadiDone[i] = true;
        }

    }
    
    printf("!!! Thread `%s` has finished SimpleThread\n", currentThread->GetName());
 
}

/// Set up a ping-pong between several threads.
///
/// Do it by launching one thread which calls `SimpleThread`, and finally
/// calling `SimpleThread` on the current thread.
void
ThreadTestSimple()
{

    for (int i = 0; i < num_threads; i++) {
        threadiDone[i] = false;
        Thread *newThread = new Thread(threads_names[i]);
        newThread->Fork(SimpleThread, NULL);
    }

    //the "main" thread also executes the same function
    SimpleThread(NULL);

   //Wait for all threads to finish if needed
   bool all_threads_finish = false;
    while (!all_threads_finish) {

        all_threads_finish = true;

        for (int i = 0; i < num_threads; i++) {
            
            if (!threadiDone[i]) {
                all_threads_finish = false;
                currentThread->Yield();
                break; 
            }

        }

    }
    printf("Test finished\n");
}

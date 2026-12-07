# Lab 12 – Producer, Consumer and the Other Tools

*Bogdan Aramă, FAF-242 · Operating Systems, UTM 2026*

## Purpose

The purpose of Lab 12 is to make the synchronization tools work together: to solve the two classic problems, producer–consumer (two counting semaphores and a mutex around a bounded buffer) and readers–writers (two semaphores), to meet the condition variable, and to build a deadlock and then remove it by taking the locks in the same order.

## Environment

The same machine and tools as in Lab 11: Ubuntu 26.04.1 LTS in VirtualBox (2 vCPU), kernel 7.0.0-38-generic, gcc 15.2.0 with `-Wall -pthread`. Everything is in `~/os-lab12`; no program produced a warning.

The variants asked by the Observe questions (`prodcons_swap.c`, `condvar_if.c`, `deadlock_nosleep.c`, `deadlock_fixed.c`) were made as copies of the originals, and each change is shown with `diff`. The `deadlock.c` handed in is the fixed version; the original stuck one is kept as `deadlock_original.c`.

On this virtual machine `sleep`/`usleep` sometimes sleep much longer than asked when the VM is idle (the timer interrupts arrive late). It changes only how long the programs take, never the order of their lines, but for the timed runs I kept one low-priority (`nice 19`) busy loop running in the background so that the times are realistic.

## Part 1. Producer and consumer

![Figure 12.1.1](img/1-1-prodcons-c-a.png)
*Figure 12.1.1: prodcons.c (first part)*

![Figure 12.1.2](img/1-2-prodcons-c-b.png)
*Figure 12.1.2: prodcons.c (end)*

![Figure 12.1.3](img/1-3-prodcons-run.png)
*Figure 12.1.3: prodcons: the buffer fills up to 4 and the producer then follows the slow consumer*

The producer puts items 1–5 almost at once (the consumer took item 1 in between), so the buffer reaches 4. From then on every `put` comes only right after a `take`: the producer can add one item only when the consumer frees one slot. After the last `put 8` the consumer empties the buffer, 3, 2, 1, 0. The whole run takes 2.45 s, about 8 × 0.3 s of the consumer's `usleep`.

**1. The producer is fast, yet "in buffer" never goes above 4. Which call stops it?**

`sem_wait(&empty)` at the start of the producer loop. `empty` starts at SIZE = 4 and counts the free slots; every `put` takes one unit. When the buffer is full, `empty` is 0 and the producer sleeps in `sem_wait` until the consumer calls `sem_post(&empty)` after a `take`.

**2. Who waits at the start: the consumer or the producer? Which call makes it wait?**

The consumer. It is created first, but `full` starts at 0 (no filled slots), so its `sem_wait(&full)` blocks until the producer has put the first item and called `sem_post(&full)`.

**3. In producer(), swap the first two lines: lock the mutex BEFORE sem_wait(&empty). Run it. What happens when the buffer is full, and why?**

![Figure 12.1.4](img/1-4-prodcons-swap.png)
*Figure 12.1.4: With the mutex taken before sem_wait(&empty) the program stops after put 5*

The program prints up to `put 5 (in buffer: 4)` and then stops forever (I stopped it with Ctrl-C, exit code 130). It is a deadlock. The producer locks the mutex and then waits in `sem_wait(&empty)` because the buffer is full, still holding the mutex. The consumer wakes up after its `usleep`, passes `sem_wait(&full)` and then waits in `pthread_mutex_lock(&lock)`, the mutex the producer holds. The producer waits for the consumer to free a slot, the consumer waits for the producer to release the mutex: neither can move. The rule is: never go to sleep on a semaphore while holding a lock that the thread which would wake you needs.

## Part 2. The condition variable

![Figure 12.2.1](img/2-1-condvar-c-a.png)
*Figure 12.2.1: condvar.c (first part)*

![Figure 12.2.2](img/2-2-condvar-c-b.png)
*Figure 12.2.2: condvar.c (end)*

![Figure 12.2.3](img/2-3-condvar-run.png)
*Figure 12.2.3: condvar: B sleeps until A has written the message*

The output is the expected one: `B: not ready, I sleep`, then after one second `A: message written` and `B: I read "hello"`.

**1. In order.c (Lab 11) the semaphore itself remembered that the message was ready. Here, which variable remembers it?**

The normal variable `int ready`, protected by the mutex `lock`. A condition variable has no memory: `pthread_cond_signal` with nobody waiting is simply lost. That is why the reader first checks `ready` (under the mutex) and only sleeps if it is still 0.

**2. Replace "while (!ready)" with "if (!ready)", compile, run. Does it still work here?**

![Figure 12.2.4](img/2-4-condvar-if.png)
*Figure 12.2.4: The version with if instead of while*

Yes. In two runs the output is the same as with `while`. Here there is only one waiter and only one signal, sent after `ready = 1`, so when B wakes up `ready` really is 1.

**3. Then why do we write while? Give one reason why a thread can wake up and still find ready == 0.**

Because waking up from `pthread_cond_wait` does not guarantee that the condition is true. POSIX allows spurious wakeups: the thread can return from `pthread_cond_wait` without any signal at all. Also, with several waiters, between the signal and the moment the woken thread gets the mutex back, another thread can take the mutex first and "use up" the condition (for example take the only item and set it back to 0). With `while` the thread checks again and goes back to sleep; with `if` it would continue with wrong data.

## Part 3. Readers and writers

![Figure 12.3.1](img/3-1-readers-c-a.png)
*Figure 12.3.1: readers.c (first part)*

![Figure 12.3.2](img/3-2-readers-c-b.png)
*Figure 12.3.2: readers.c (end)*

![Figure 12.3.3](img/3-3-readers-run.png)
*Figure 12.3.3: Two runs of readers*

In both runs writer 1 writes 10 alone, then the three readers are inside together (the second run shows the counter 1, 2, 3 exactly as in the sheet), and only after the last reader leaves does writer 2 write 20 alone. In the first run the readers printed in the order 2, 1, 3 and two of them showed "3": `readers` is printed after `rlock` is released, so the value printed can already include a reader that came in a moment later.

**1. Three readers are inside at the same time, but a writer is always alone. Which two lines of reader() make that possible?**

`if (++readers == 1) sem_wait(&room);` and `if (--readers == 0) sem_post(&room);`. Only the first reader that comes in takes the room (and if a writer is inside, it waits there, holding `rlock`, so the other readers wait behind it). The next readers see `readers > 1` and go in without touching `room`. Only the last reader that leaves gives the room back. The writer takes `room` itself, so it can enter only when there is no reader, and no reader can enter while it is there.

**2. Why does the counter readers need its own lock (rlock)? What could go wrong without it?**

`++readers` and `--readers` are read-modify-write operations, the same race as `counter++` in Lab 11, and the test that follows them must happen together with the change. Without `rlock` two readers arriving together could both read 0 and both write 1: both would think they are the first and both would call `sem_wait(&room)`, and the second one would block forever (the room is already taken by the first). Or two readers leaving together could both see the counter go to 0 (or neither of them), so `room` would be posted twice, letting a writer in together with readers, or never, so the writers would wait forever.

**3. Imagine readers that keep arriving without a pause. What happens to writer 2?**

It may never get in. As long as at least one reader is inside, every new reader enters immediately (`readers` never drops to 0), so `sem_post(&room)` is never called and writer 2 waits in `sem_wait(&room)` forever, although it is not blocked by any deadlock. This is starvation: this solution favours the readers. A fair version would make new readers wait as soon as a writer is waiting (for example with a third semaphore that both readers and writers pass first).

## Part 4. Build a deadlock, then remove it

![Figure 12.4.1](img/4-1-deadlock-c-a.png)
*Figure 12.4.1: deadlock.c, original version (first part)*

![Figure 12.4.2](img/4-2-deadlock-c-b.png)
*Figure 12.4.2: deadlock.c, original version (end)*

![Figure 12.4.3](img/4-3-deadlock-stuck.png)
*Figure 12.4.3: The two threads are stuck; timeout kills the program (exit code 124)*

![Figure 12.4.4](img/4-4-deadlock-ps.png)
*Figure 12.4.4: ps -L: the main thread and both workers sleep in futex_do_wait*

While it is stuck, `ps -L` shows three threads of `./deadlock` (the main thread waiting in `pthread_join` and the two workers), all in state `S` (sleeping) in the kernel function `futex_do_wait`. A deadlock uses no CPU; the threads simply wait for each other forever.

**1. In the stuck run, which thread holds which mutex, and which one is each thread waiting for? Draw the circle.**

Thread `one` holds A and waits for B; thread `two` holds B and waits for A:

```
        holds              waits for
  one ──────────► A ◄──────────────── two
   ▲                                   │
   │ waits for                   holds │
   └─────────────── B ◄────────────────┘
```

one → (wants) B → (held by) two → (wants) A → (held by) one: a circular wait. Each thread got its first mutex during the `sleep(1)` of the other, and neither will ever release it.

**2. Remove both sleep(1) lines from the ORIGINAL version and run it ten times. Does it still always hang? Why is that worse, not better?**

![Figure 12.4.5](img/4-5-deadlock-nosleep.png)
*Figure 12.4.5: Without the sleeps: 2 of 10 runs hang (exit 124)*

![Figure 12.4.6](img/4-6-deadlock-nosleep-100.png)
*Figure 12.4.6: 100 runs without the sleeps: 62 hang*

No: in my ten runs only runs 1 and 4 hung, the other eight finished normally (exit 0). Over 100 runs 62 hung. Without the sleep the window is tiny: often one thread takes both mutexes and releases them before the other thread starts, and then there is no deadlock. That is worse, because the bug is still there but now it appears only sometimes: the program can pass every test on the developer's machine and then freeze in production, and a hang that happens "only sometimes" is much harder to reproduce and debug than one that happens every time.

**3. In one sentence: why can taking the locks in the same order never deadlock?**

![Figure 12.4.7](img/4-7-deadlock-fixed.png)
*Figure 12.4.7: The fix (two() takes A first, then B) and the run that ends with exit code 0*

![Figure 12.4.8](img/4-8-deadlock-fixed-20.png)
*Figure 12.4.8: 20 runs of the fixed version: none hangs*

Because a circle needs some thread to hold a "later" lock while it waits for an "earlier" one, and with a single global order (always A before B) every thread waits only for locks that come after everything it already holds, so the waits can never close into a circle.

In the fixed run `two` happened to get A first: it printed both lines and released both mutexes, and only then could `one` take A and B; the program ends with `done` and exit code 0. (The text of `two`'s first line still says "I have B, I want A" because only the locking lines were changed, as in the sheet.) 20 runs in a row all finished.

## Conclusions

Producer–consumer showed three tools working together: `empty` stops the producer when the buffer is full, `full` stops the consumer when it is empty, and the mutex protects the buffer itself. The order matters: taking the mutex before `sem_wait(&empty)` turns a correct program into a deadlock as soon as the buffer is full.

The condition variable separates the state (`ready`, protected by a mutex) from the waiting; `pthread_cond_wait` releases the mutex while sleeping and the condition must always be re-checked in a `while`. Readers–writers showed how a counter with its own lock lets many readers share the data while a writer stays alone, at the price of possible writer starvation.

Finally, two mutexes taken in opposite order produced a real deadlock (both threads asleep in the kernel, forever). Without the `sleep` the same bug became intermittent, which is worse. Taking the locks in one fixed order removes the circular wait and with it the deadlock.

# Lab 11 – The Race and the Semaphore

*Bogdan Aramă, FAF-242 · Operating Systems, UTM 2026*

## Purpose

The purpose of Lab 11 is to see a race condition happen (two threads that change the same variable lose work), to fix it with a mutex and with a semaphore, and then to use the same semaphore in its three roles: as a lock (start value 1), as a signal (start value 0) and as a counter (start value N).

## Environment

| Item | Value |
|---|---|
| Machine | VirtualBox virtual machine, 2 vCPU, 4 GiB RAM, 25 GB disk |
| Operating system | Ubuntu 26.04.1 LTS (GNOME, Wayland) |
| Kernel | Linux 7.0.0-38-generic, x86_64 |
| Shell / terminal | GNU bash, Ptyxis terminal |
| Compiler | gcc 15.2.0, glibc POSIX threads (-pthread) |

All programs are in `~/os-lab11`, compiled with `gcc -Wall -pthread` and without `-O2`, as the sheet asks. None of them produced a warning. The machine has 2 CPUs, so two threads really run at the same time.

## Getting started

![Figure 11.0.1](img/0-1-start.png)
*Figure 11.0.1: Compiler version, number of CPUs and the source files*

## Part 1. See the race

![Figure 11.1.1](img/1-1-race-c.png)
*Figure 11.1.1: race.c*

![Figure 11.1.2](img/1-2-race-run.png)
*Figure 11.1.2: Five runs of race*

The results were 1 239 353, 2 000 000, 1 217 348, 1 243 392 and 1 234 837: almost half of the additions are lost. One run gave exactly 2 000 000. That does not mean the code is correct: in that run the first thread probably finished its million additions (a few milliseconds) before the second thread was really running, so the two loops never overlapped. A race is a bug that shows up only when the timing is bad, and that is exactly what makes it dangerous.

**1. counter++ looks like one step. Write the three steps the CPU really does.**

1. load: read `counter` from memory into a register (`mov counter, %rax`);
2. add: add 1 to the register (`add $1, %rax`);
3. store: write the register back into `counter` in memory (`mov %rax, counter`).

Without `-O2` gcc really generates these three separate instructions for `counter++`, as `objdump` shows: `mov counter,%rax`, `add $0x1,%rax`, `mov %rax,counter`.

![Figure 11.1.3](img/1-3-objdump.png)
*Figure 11.1.3: counter++ in race is three instructions; in atomic it is one lock addq*

**2. Describe, with those steps, how two threads can lose one addition.**

Let `counter` be 100. Thread A loads 100 into its register. Before A stores, thread B (on the other CPU, or after a context switch) also loads 100. A adds 1 and stores 101. B adds 1 to its own copy and also stores 101. Two additions were done, but `counter` grew by only 1: the store of B overwrote the result of A. Every time this happens one addition is lost.

**3. Why is the result different at every run?**

Because the interleaving of the two threads is decided by the scheduler and by the hardware (which CPU each thread gets, when interrupts arrive, cache timing), and it is different every time. The number of overlaps where both threads read the same old value is different in each run, so the number of lost additions is different too.

## Part 2. Fix it: mutex, then semaphore

![Figure 11.2.1](img/2-1-mutex-c.png)
*Figure 11.2.1: mutex.c*

![Figure 11.2.2](img/2-2-sem-c.png)
*Figure 11.2.2: sem.c*

![Figure 11.2.3](img/2-3-mutex-sem-run.png)
*Figure 11.2.3: mutex and sem, three runs each*

![Figure 11.2.4](img/2-4-time.png)
*Figure 11.2.4: time of one run of race, mutex and sem*

![Figure 11.2.5](img/2-5-time-10.png)
*Figure 11.2.5: Ten runs of each program*

The programs are so short that one run takes only a few hundredths of a second, and single measurements on the virtual machine are noisy (in Figure 11.2.4 `sem` happened to be faster than `mutex`). Ten runs of each give a clearer picture: race 0.24 s, mutex 0.59 s, sem 0.51 s. The race is the fastest (and wrong); both locked versions are more than twice slower.

**1. Run mutex and sem three times each. Is the answer always 2 000 000?**

Yes, all six runs print `counter = 2000000 (expected 2000000)`. Only one thread can be between lock and unlock (or between `sem_wait` and `sem_post`), so the three steps of `counter++` of one thread can no longer be cut by the other thread.

**2. What would happen in sem.c with sem_init(&s, 0, 2)? Try it and explain.**

![Figure 11.2.6](img/2-6-sem2.png)
*Figure 11.2.6: The semaphore started at 2*

The answer is wrong again: 1 992 270, 1 997 470, 1 995 330. A semaphore started at 2 lets two threads pass `sem_wait` at the same time (2 → 1 → 0), so both threads can be inside the critical section together and the race comes back. Fewer additions are lost than in `race.c`, because each thread still spends time in `sem_wait`/`sem_post`, so the two `counter++` overlap less often, but the result is still not correct. To protect a critical section the semaphore must start at 1.

**3. Why is the locked version slower?**

Because for every single addition each thread now also locks and unlocks: 2 million lock and 2 million unlock operations, each an atomic instruction on a shared memory location that the two CPUs pass back and forth between their caches. When the lock is taken, the other thread has to wait, and if it waits longer it goes into the kernel (a `futex` system call) to sleep and be woken up. The real work, `counter++`, is tiny compared with this cost, and the two threads no longer work in parallel: they take turns.

## Part 3. A semaphore as a signal

![Figure 11.3.1](img/3-1-order-c-a.png)
*Figure 11.3.1: order.c (first part)*

![Figure 11.3.2](img/3-2-order-c-b.png)
*Figure 11.3.2: order.c (end)*

![Figure 11.3.3](img/3-3-order-run.png)
*Figure 11.3.3: order: B waits for A*

The output is the expected one. `B: waiting for the message...` appears at once, then nothing happens for one second, then `A: message written` and `B: I read "hello"`. `time` shows 1.02 s of real time but only 0.001 s of user time: B was not spinning, it was asleep in `sem_wait`. (One earlier run took 2.9 s: on the virtual machine `sleep(1)` sometimes sleeps longer when the host is busy, but the order of the lines is always the same.)

**1. Change the start value to 1 (sem_init(&ready, 0, 1)), compile, run. What does B read now, and why?**

![Figure 11.3.4](img/3-4-order-start1.png)
*Figure 11.3.4: The signal semaphore started at 1*

B reads an empty string: `B: I read ""`, and only after that A prints `message written`. With the value 1 the door is already open: B's `sem_wait` takes the unit at once (1 → 0) and does not wait for A. `message` is a global array, so it is still all zeros and B prints nothing between the quotes. The semaphore no longer says "the message is ready".

**2. Put it back to 0. In one sentence: what does a semaphore that starts at 0 mean?**

A semaphore that starts at 0 means "the event has not happened yet": whoever calls `sem_wait` sleeps until another thread announces the event with `sem_post`.

## Part 4. A semaphore as a counter: the parking lot

![Figure 11.4.1](img/4-1-parking-c-a.png)
*Figure 11.4.1: parking.c (first part)*

![Figure 11.4.2](img/4-2-parking-c-b.png)
*Figure 11.4.2: parking.c (end)*

![Figure 11.4.3](img/4-3-parking-run.png)
*Figure 11.4.3: Six cars, three places*

Cars 1, 2 and 3 enter at once (inside 1, 2, 3); cars 4, 5 and 6 have to wait. After one second the first three leave, and as each place is given back a waiting car enters. The program takes 2.02 s: two "rounds" of three cars.

**1. What is the largest value of "inside" you see? Which line of code guarantees it?**

3, never more. It is guaranteed by `sem_wait(&places);` at the start of `car()`, together with `sem_init(&places, 0, PLACES)`: the semaphore starts at 3 and every car that enters takes one unit, so the fourth car finds 0 and sleeps until a car that leaves calls `sem_post(&places)`. The mutex only keeps `inside++` and its `printf` together; it does not limit the number of cars.

**2. Set PLACES to 1. What does the semaphore become?**

![Figure 11.4.4](img/4-4-parking-1.png)
*Figure 11.4.4: The parking lot with one place*

It becomes a mutex (a binary semaphore, as in sem.c): only one car can be inside, `inside` is always 1 or 0 and the cars strictly take turns, enter–leave, enter–leave. The program now takes 6.1 s, one second per car.

## Optional: no lock at all

![Figure 11.5.1](img/5-1-atomic-c.png)
*Figure 11.5.1: atomic.c*

![Figure 11.5.2](img/5-2-atomic-run.png)
*Figure 11.5.2: atomic is correct and about twice faster than the mutex*

`atomic.c` always gives 2 000 000, and ten runs take 0.29 s against 0.61 s for the mutex. `atomic_fetch_add` compiles to one `lock addq` instruction (Figure 11.1.3): the CPU itself makes load–add–store indivisible, so there is no lock to take, no waiting and no system call. It only works for simple operations on one variable; a critical section with several steps (like the parking lot) still needs a mutex or a semaphore.

## Conclusions

The lab showed that `counter++` on a shared variable is not one operation but three (load, add, store), and that two threads that interleave those steps lose updates, a different number every time. The fix is to make the critical section exclusive: with a mutex or with a semaphore started at 1 the answer is always 2 000 000, but the program is more than twice slower, because every addition now pays for a lock and the threads take turns.

The same semaphore does three different jobs depending only on its start value: 1 makes it a lock, 0 makes it a signal (B sleeps until A posts, without using the CPU), and N makes it a counter of free resources (never more than 3 cars in the parking lot). Starting it with the wrong value breaks the program in a visible way: 2 lets the race back in, and 1 instead of 0 lets B read the message before it exists.

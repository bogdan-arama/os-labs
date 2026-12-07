# Lab 17 – Threads Share Memory, and Race

*Bogdan Aramă, FAF-242 · Operating Systems, UTM 2026*

## Purpose

The purpose of Lab 17 is to see both sides of threads sharing memory: two threads of one process see the same variable immediately (their power), and when both change it without protection, updates are lost (their danger). Then the race is made worse with four threads, and a fix is proposed.

## Environment

| Item | Value |
|---|---|
| Machine | VirtualBox virtual machine, 2 vCPU, 4 GiB RAM, 25 GB disk |
| Operating system | Ubuntu 26.04.1 LTS (GNOME, Wayland) |
| Kernel | Linux 7.0.0-38-generic, x86_64 |
| Compiler | gcc 15.2.0, `-Wall -Wextra -pthread`, no optimization |

The programs are in `~/os-lab17`. `fire4.c` is `fire.c` with an array of four threads (Part 2). Neither gives a warning.

![Figure 17.0.1](img/0-1-start.png)
*Figure 17.0.1: Compiler version, number of CPUs and the source files*

## Part 1. Shared and racing

![Figure 17.1.1](img/1-1-fire-c.png)
*Figure 17.1.1: fire.c*

![Figure 17.1.2](img/1-2-fire-run.png)
*Figure 17.1.2: Four runs of fire*

The four runs ended with 1 017 918, 1 220 791, 1 000 000 and 1 231 400 instead of 2 000 000. In runs 2 and 4 thread 2 started when thread 1 had already counted to 211 137 and 208 927. In runs 1 and 3 both threads printed 0, because thread 2 started before thread 1 had done its first addition.

**Thread 2 prints a non-zero counter at the start. What does that prove about the memory of the two threads?**

That the two threads share the same memory. `counter` is one global variable, at one address, in the address space of the process. Thread 2 never wrote to it, yet it reads 211 137: the value written by thread 1 a moment before. Threads have their own stack and registers, but the globals and the heap are common. (Two processes made with `fork` would each have their own copy, and the child would see only the value from the moment of the fork.)

**Why is the final counter less than 2000000, and different each run? Explain with the three steps of counter++.**

`counter++` is three machine instructions: load `counter` into a register, add 1 to the register, store the register back into `counter`. When the threads run at the same time on the two CPUs, both can load the same value, for example 500, both add 1 in their own register, and both store 501. Two additions were made, but the counter grew by one: the second store overwrote the first. Each such overlap loses one update, and the program does it two million times. How many overlaps happen depends on the timing of the two threads (when each one starts, which CPU it gets, interrupts, cache traffic), which is different in every run, so the result is different too. Run 3 is an extreme case: the result is exactly 1 000 000, as if every addition of one of the threads had been overwritten.

## Part 2. Make it worse, then think

![Figure 17.2.1](img/2-1-fire4-diff.png)
*Figure 17.2.1: fire4.c: four threads in an array instead of a and b*

![Figure 17.2.2](img/2-2-fire4-run.png)
*Figure 17.2.2: Three runs of fire4*

![Figure 17.2.3](img/2-3-loss-compare.png)
*Figure 17.2.3: Twenty runs of each: the loss with two and with four threads*

With four threads the three runs ended at 2 214 493, 2 573 066 and 2 246 927 out of 4 000 000, so 36–45% of the additions were lost. In absolute numbers the loss is clearly bigger: about 1.5–1.8 million lost updates against about 0.8–1 million with two threads.

Over twenty runs of each program (Figure 17.2.3) the difference is even clearer: two threads lost on average 9.1% (at most 49.1%), four threads lost on average 24.7% (at most 73.4%). The averages are low because many runs lost nothing (15 of 20 with two threads, 6 of 20 with four): each thread needs only a few milliseconds for its million additions, and on this virtual machine the second CPU is often idle and slow to wake up, so sometimes the first thread finishes before the next one really runs and the threads never overlap. This is the treacherous side of a race: the same program is sometimes correct and sometimes loses three quarters of its work. With more threads than CPUs there is more overlap and more preemption in the middle of `counter++`, so the loss grows.

**In one sentence: what single idea would stop the lost updates?**

Make `counter++` a critical section that only one thread can execute at a time (mutual exclusion: a lock such as a mutex around the read–add–write, or a single atomic instruction that does all three steps indivisibly), so that no other thread can read the counter between another thread's load and its store.

## Conclusions

Threads of one process share their global memory: what one thread writes, another sees immediately, which is why thread 2 could start from 211 137. The same sharing is dangerous: `counter++` is three separate steps, and two threads that interleave them overwrite each other's results. The lost updates are different in every run and grow with the number of threads (on average 9% with two threads, 25% with four), and on some runs nothing is lost at all, which makes such a bug easy to miss in testing. The cure is mutual exclusion around the read–modify–write, the lock that Labs 11 and 12 build with mutexes, semaphores and atomic operations.

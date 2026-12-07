# Lab 13 – Semaphores in Your Own Kernel (xv6)

*Bogdan Aramă, FAF-242 · Operating Systems, UTM 2026*

## Purpose

In Labs 11 and 12 the semaphores came from the C library. The purpose of Lab 13 is to build them inside the xv6 kernel, as three new system calls: `sem_init` (24), `sem_down` (25) and `sem_up` (26). A kernel semaphore is just a number, a spinlock that protects it, and the kernel's sleep and wakeup, so a process that waits really sleeps and uses no CPU.

## Environment

| Item | Value |
|---|---|
| Host system | Ubuntu 26.04.1 LTS in VirtualBox (2 vCPU, 4 GiB RAM) |
| Cross compiler | riscv64-linux-gnu-gcc 15.2 |
| Emulator | QEMU 10.2 (qemu-system-riscv64, machine virt, 3 harts) |
| xv6 source | mit-pdos/xv6-riscv, revision 06aad25, branch lab, with trace from Lab 10 |

`trace` (23) from Lab 10 stays in the tree, so the new numbers follow it. I also added the three new names to the `syscallnames` table of trace, so `trace` can print them too. The two Lab 13 commits are saved as `semaphores.patch`.

## Part 1. The numbers and the user side

![Figure 13.1.1](img/1-1-diff-numbers.png)
*Figure 13.1.1: The numbers 24–26, the declarations, the stubs and the two programs in UPROGS*

![Figure 13.1.2](img/1-2-semtest-c-a.png)
*Figure 13.1.2: user/semtest.c (first part): the order test*

![Figure 13.1.3](img/1-2-semtest-c-b.png)
*Figure 13.1.3: user/semtest.c (end): the ping-pong test*

![Figure 13.1.4](img/1-3-mix-c.png)
*Figure 13.1.4: user/mix.c*

![Figure 13.1.5](img/1-4-check1.png)
*Figure 13.1.5: Check 1: the calls reach the kernel, which does not know them yet*

The first lines are exactly the expected ones: `3 semtest: unknown sys call 24`, `4 semtest: unknown sys call 25`, and then `child: I ran after the parent` comes BEFORE `parent: done, I let the child go`. Every semaphore call returns -1 without doing anything, so the child does not wait and runs while the parent is still in `pause(10)`. Ping and pong are mixed with the error lines, and all of ping comes before all of pong.

## Part 2. The kernel side

![Figure 13.2.1](img/2-1-sem-c-a.png)
*Figure 13.2.1: kernel/sem.c: the table of semaphores and sem_init*

![Figure 13.2.2](img/2-2-sem-c-b.png)
*Figure 13.2.2: kernel/sem.c: sem_down*

![Figure 13.2.3](img/2-3-sem-c-c.png)
*Figure 13.2.3: kernel/sem.c: sem_up*

![Figure 13.2.4](img/2-4-diff-makefile-syscall.png)
*Figure 13.2.4: sem.o in OBJS and the three entries in the system call table*

![Figure 13.2.5](img/2-5-check2.png)
*Figure 13.2.5: Check 2: semtest*

The build compiled `kernel/sem.c` and the output of semtest is exactly the expected one: the parent waits 10 ticks, yet the child prints second, because it was asleep in `sem_down(0)` until the parent's `sem_up(0)`. Ping and pong alternate strictly three times, and the test ends with `semtest: OK`.

## Part 3. A semaphore as a lock: mix

![Figure 13.3.1](img/3-1-mix-nolock.png)
*Figure 13.3.1: Two runs of mix without the lock*

![Figure 13.3.2](img/3-2-mix-lock.png)
*Figure 13.3.2: mix lock: every line is whole*

Without the lock the letters of the two processes mix differently in each run (`bbbbbAAbAbAAAAAAAAAA...`, `AAbbAbAbAbAbAbAbAb...`), and some lines are cut and continued on the next line. With `mix lock` all five A lines come first and then the five b lines, each one whole.

**1. Without the lock, why do the letters mix? (How many system calls does one line cost?)**

Because `lines()` prints one letter per `write` system call: one line of 30 letters plus the new line costs 31 system calls, and 5 lines cost 155 per process. The two processes run at the same time on two of the three harts of QEMU (and can also be switched by the timer), and the console receives each single-byte `write` on its own, so the bytes of the two processes interleave in whatever order the calls arrive. Nothing groups the 31 calls of one line together.

**2. With the lock every line is whole. Which two lines of mix.c make one line a critical section?**

`if (uselock) sem_down(3);` before the inner `for` that writes the letters, and `if (uselock) sem_up(3);` after it. Semaphore 3 starts at 1 (`sem_init(3, 1)`), so only one process at a time can be between them: the other one sleeps in `sem_down(3)` until the whole line (31 writes) is finished.

**3. In sem_down the test is "while (s->value == 0)", not "if". Why can a process wake up and still find 0?**

Because `wakeup(s)` wakes up every process that sleeps on that address, not just one. If two processes wait and `sem_up` adds one unit, both become runnable, but only the first one that gets the spinlock back can decrement the value; the second one finds 0 again and must go back to sleep. It is also possible that a third process calls `sem_down` and takes the unit in the short moment between the wakeup and the moment the woken process re-acquires the spinlock. With `if` the value could go below 0 and two processes would be inside a critical section that allows only one. (The loop is also where `killed()` is checked, so that a killed process does not keep waiting.)

**4. sem_down calls release(&s->lock) BEFORE sleep(). What would go wrong if it slept holding the spinlock?**

Nobody could ever wake it up: `sem_up` must first `acquire(&s->lock)` to increment the value and call `wakeup`, so it would spin forever on a lock owned by a sleeping process, and that CPU would hang with interrupts off. In this xv6 it would not even get that far: `sleep()` calls `sched()`, which checks that the process holds no lock other than its own `p->lock` (`if (mycpu()->noff != 1) panic("sched locks")`), so the kernel would panic. The race between `release` and `sleep` (a `sem_up` coming in between) is handled by `sleep_prepare`: it registers the channel first, `wakeup` clears `p->chan`, and `sleep()` then returns at once instead of sleeping, so no wakeup is lost.

## Optional: sem_trydown

I added a fourth call, `sem_trydown(id)` (number 27): the same as `sem_down`, but if the value is 0 it returns -1 immediately instead of sleeping. The user program `trydown` shows both answers.

![Figure 13.4.1](img/4-1-trydown-kernel.png)
*Figure 13.4.1: sys_sem_trydown in kernel/sem.c*

![Figure 13.4.2](img/4-2-trydown-c.png)
*Figure 13.4.2: user/trydown.c*

![Figure 13.4.3](img/4-3-trydown-run.png)
*Figure 13.4.3: trydown: success (0), then -1 without sleeping; semtest still passes*

Semaphore 4 starts at 1: the first `sem_trydown` takes the unit and returns 0, the second finds 0 and returns -1 at once (the program does not block), after `sem_up` it succeeds again, and an invalid id gives -1. `semtest` still prints `semtest: OK` with the new kernel.

## Hand-in

![Figure 13.4.4](img/3-3-commit.png)
*Figure 13.4.4: The Lab 13 commit: 8 files changed, 168 insertions*

![Figure 13.4.5](img/4-4-commit-optional.png)
*Figure 13.4.5: The optional sem_trydown commit*

The xv6 tree on the `lab` branch now has the commits of Labs 2–8, Lab 10 (trace), Lab 13 (semaphores) and the optional sem_trydown, with `semtest` printing `semtest: OK`.

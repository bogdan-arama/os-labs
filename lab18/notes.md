# Lab 18 – Build a User-Level Thread Switch (xv6)

*Bogdan Aramă, FAF-242 · Operating Systems, UTM 2026*

## Purpose

The purpose of Lab 18 is to build a tiny thread library entirely in user space, with no kernel changes: create threads, give each one its own stack and saved registers, and switch between them by saving and restoring the callee-saved registers, exactly like the kernel's `swtch`, but in my own code.

## Environment

| Item | Value |
|---|---|
| Host system | Ubuntu 26.04.1 LTS in VirtualBox (2 vCPU, 4 GiB RAM) |
| Cross compiler | riscv64-linux-gnu-gcc 15.2 |
| Emulator | QEMU 10.2 (qemu-system-riscv64, machine virt, 3 harts) |
| xv6 source | mit-pdos/xv6-riscv, revision 06aad25, branch lab (with Labs 10 and 13) |

![Figure 18.0.1](img/0-1-setup-check.png)
*Figure 18.0.1: bash os2026-setup.sh --check passes ("All set")*

## Part 1. The switch

### 1.1 user/uthread.c

I filled the three TODO places of the skeleton:

- `struct context` has the 14 registers that must survive a call: `ra`, `sp` and `s0`–`s11`, each a `uint64`, in this order, so that their offsets are 0, 8, 16, …, 104;
- `thread_create` sets `t->ctx.ra = (uint64)func` and `t->ctx.sp = (uint64)(t->stack + STACK_SIZE)`: the stack grows down on RISC-V, so the thread starts at the top (the end) of its own 8 KB array, which is 16-byte aligned;
- `thread_schedule` marks the next thread RUNNING, remembers the old one, makes the next one current and calls `thread_switch(&old->ctx, &next_thread->ctx)`.

`thread_b` and `thread_c` are copies of `thread_a` with the letter changed and each waiting for the other two started flags.

![Figure 18.1.1](img/1-1-uthread-c-context.png)
*Figure 18.1.1: struct context with ra, sp and s0–s11, and struct thread*

![Figure 18.1.2](img/1-2-uthread-c-schedule.png)
*Figure 18.1.2: thread_schedule: round robin and the switch*

![Figure 18.1.3](img/1-3-uthread-c-create.png)
*Figure 18.1.3: thread_create sets ra and sp; thread_yield*

![Figure 18.1.4](img/1-4-uthread-c-thread-b.png)
*Figure 18.1.4: thread_b (a copy of thread_a that waits for a and c)*

### 1.2 user/uthread_switch.S

`thread_switch` has the same shape as `swtch` in `kernel/swtch.S`: 14 `sd` instructions store the registers of the current thread into `*old` (a0), 14 `ld` instructions load the registers of the next thread from `*new` (a1), and `ret` jumps to the `ra` that was just loaded.

![Figure 18.1.5](img/1-5-uthread-switch-s.png)
*Figure 18.1.5: user/uthread_switch.S*

### 1.3 Makefile

![Figure 18.1.6](img/1-6-makefile.png)
*Figure 18.1.6: _uthread in UPROGS and its own link rule, with uthread_switch.o*

`_uthread` needs its own rule because it is linked from two object files, `uthread.o` and `uthread_switch.o`; the generic `_%: %.o` rule would link only one.

## Part 2. Run it

![Figure 18.2.1](img/2-1-uthread-start.png)
*Figure 18.2.1: The start of uthread: the three threads take turns (scrolled back in the terminal)*

![Figure 18.2.2](img/2-2-uthread-end.png)
*Figure 18.2.2: The end of uthread*

![Figure 18.2.3](img/2-3-uthread-grep-wc.png)
*Figure 18.2.3: The three exit lines, and 307 lines of output in total*

The output is exactly the expected one: `thread_a started`, `thread_b started`, `thread_c started`, then the round robin c, a, b: `thread_c 0`, `thread_a 0`, `thread_b 0`, `thread_c 1`, … up to `thread_b 99`, then `thread_c: exit after 100`, `thread_a: exit after 100`, `thread_b: exit after 100` and `thread_schedule: no runnable threads`. `uthread | wc` counts 307 lines: 3 "started" + 300 counting lines + 3 "exit" + the final message.

The order is c, a, b because when all three have started, thread_c is the one running (it was the last to start); its `thread_yield` looks for the next RUNNABLE thread after itself, wraps around past the free slot of `main` (all_thread[0]) to thread_a, then thread_b, then thread_c again. When a thread finishes it marks itself FREE and calls `thread_schedule`, so only the remaining ones keep turning, and when none is left the scheduler prints its message and exits.

**What exactly does thread_switch save and load? Why is ra the register that makes execution continue in the other thread?**

It saves into the old thread's `struct context` and loads from the new one exactly the 14 callee-saved registers: `ra` (return address), `sp` (stack pointer) and `s0`–`s11`. Those are the only ones needed: `thread_switch` is called like a normal C function, so by the RISC-V calling convention the caller already assumes that all the caller-saved registers (a0–a7, t0–t6) can be destroyed by the call, and the compiler has saved whatever it still needs on the thread's stack. Loading `sp` switches to the other thread's stack, and with it to all of its local variables and saved frames.

`ra` is what makes execution continue in the other thread because `thread_switch` ends with `ret`, which is simply "jump to the address in ra". After the 14 loads, `ra` no longer holds the address in the current thread's `thread_schedule` that called `thread_switch`, but the one saved by the other thread when it called `thread_switch` itself, so `ret` "returns" into the other thread's `thread_schedule`, which returns into its `thread_yield` and its loop. For a brand-new thread there is no earlier call: `thread_create` put the address of `func` into `ctx.ra` and the top of its stack into `ctx.sp`, so the first `ret` jumps to the start of `thread_a` (or b, c) on a fresh stack. Without these two lines the first switch would load ra = 0 and sp = 0 and jump nowhere.

## Hand-in

![Figure 18.2.4](img/2-4-commit.png)
*Figure 18.2.4: The Lab 18 commit on top of the earlier labs*

The xv6 tree on the `lab` branch has the commit `Lab 18: user-level threads (uthread, thread_switch)`; the change is also saved as `uthread.patch`.

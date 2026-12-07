# Lab 10 – Add Your Own System Call: trace (xv6)

*Bogdan Aramă, FAF-242 · Operating Systems, UTM 2026*

## Purpose

The purpose of Lab 10 is to change the xv6 kernel for the first time: to add a new system call, `trace`, that makes a process print every system call it makes (what strace did on Linux in Lab 9). The number 23 is followed from a user program, through the `ecall` stub, down to a function in the kernel.

## Environment

| Item | Value |
|---|---|
| Host system | Ubuntu 26.04.1 LTS in VirtualBox (2 vCPU, 4 GiB RAM) |
| Cross compiler | riscv64-linux-gnu-gcc 15.2 |
| Emulator | QEMU 10.2 (qemu-system-riscv64, machine virt, 3 harts) |
| xv6 source | mit-pdos/xv6-riscv, revision 06aad25, branch lab, in ~/xv6-riscv |

Before starting, the programs of Labs 2–8 were committed on the `lab` branch, so that the Lab 10 commit contains only the trace changes. The complete change is also saved as `trace.patch` in this folder.

## Part 1. The number and the user side

Four one-line edits: `#define SYS_trace 23` in `kernel/syscall.h`, `int trace(int);` in `user/user.h`, `entry("trace");` in `user/usys.pl` and `$U/_trace\` in UPROGS. Then `user/trace.c` was created exactly as in the sheet.

![Figure 10.1.1](img/1-1-diff-user-side-a.png)
*Figure 10.1.1: git diff of the Makefile and kernel/syscall.h*

![Figure 10.1.2](img/1-1-diff-user-side-b.png)
*Figure 10.1.2: git diff of user/user.h and user/usys.pl*

![Figure 10.1.3](img/1-2-trace-c.png)
*Figure 10.1.3: user/trace.c*

![Figure 10.1.4](img/1-3-check1.png)
*Figure 10.1.4: Check 1: the generated stub and "unknown sys call 23"*

The generated `user/usys.S` really contains the three instructions `li a7, SYS_trace`, `ecall`, `ret`. In xv6 the kernel answers exactly as expected: `3 trace: unknown sys call 23` and `trace: failed`. The program executed `ecall` with 23 in register a7 and the kernel received it, but its table had no function at index 23, so `syscall()` printed the message and returned -1.

## Part 2. The kernel side

![Figure 10.2.1](img/2-1-diff-proc-h-sysproc.png)
*Figure 10.2.1: The trace_mask field in struct proc and the handler sys_trace*

![Figure 10.2.2](img/2-2-diff-syscall-table.png)
*Figure 10.2.2: kernel/syscall.c: the declaration, place 23 in the table and the start of the names table*

![Figure 10.2.3](img/2-3-diff-syscall-print.png)
*Figure 10.2.3: kernel/syscall.c: the end of the names table and the print after the call*

![Figure 10.2.4](img/2-4-diff-fork.png)
*Figure 10.2.4: kernel/proc.c: the child inherits the mask in fork*

On the first build the `printk` line came out broken over two lines (my editing script turned `\n` into a real new line). The build would have failed, so I fixed the string to `"%d: syscall %s -> %ld\n"` before building; Figure 10.2.3 shows the final version.

![Figure 10.2.5](img/2-5-check2.png)
*Figure 10.2.5: Check 2: trace 32 grep hello README*

The numbers are exactly the expected ones: 1023, 965, 453 and 0. `ls README` confirms the size: 1023 + 965 + 453 = 2441 bytes. The pieces have these sizes because `grep` reads into a buffer of 1024 bytes (`read(fd, buf + m, sizeof(buf) - m - 1)`): the first read fills 1023 bytes, and the next reads are shorter because the incomplete last line stays at the start of the buffer.

## Part 3. Play with the mask

![Figure 10.3.1](img/3-1-all-calls.png)
*Figure 10.3.1: All the calls (mask 2147483647)*

![Figure 10.3.2](img/3-2-forkforkfork-end.png)
*Figure 10.3.2: Only fork (mask 2) on usertests forkforkfork (end of the output)*

![Figure 10.3.3](img/3-3-write.png)
*Figure 10.3.3: Only write (mask 65536) on echo hi*

![Figure 10.3.4](img/3-4-open-close.png)
*Figure 10.3.4: Only open and close (mask 2129920)*

With all bits on, the whole life of `grep` is visible: `trace -> 0` (the call that set the mask), `exec -> 3` (exec returns argc, here 3: grep, hello, README), `open -> 3`, the four reads and `close -> 0`. In forkforkfork the processes keep forking until the process table (NPROC = 64) is full; the last forks return -1, and the test still ends with `OK` and `ALL TESTS PASSED`.

**1. In trace 32 grep hello README why do you see only read, and not open or close?**

Because the mask is read bit by bit and 32 = 2^5 has only bit 5 on, which is `SYS_read`. The kernel prints a call only if `(p->trace_mask >> num) & 1` is 1. For `open` (15) and `close` (21) bits 15 and 21 of 32 are 0, so they run normally but nothing is printed.

**2. In forkforkfork, three different pids print lines. Which line of code from Part 2 makes that possible?**

`np->trace_mask = p->trace_mask;` in `fork()` (kernel/proc.c). The mask is stored in the `struct proc` of the process that called `trace`; without this line every child would start with a zeroed mask and print nothing. With it the mask is copied to every child, grandchild and so on, which is why pids 18, 19, 20 and even 66 print `syscall fork` lines. The mask also survives `exec`, because exec replaces the memory of the process but keeps its `struct proc`.

**3. In trace 65536 echo hi the trace line is printed between "hi" and the new line. Why? (How many times does echo call write?)**

`echo` calls `write` twice: `write(1, "hi", 2)` and then `write(1, "\n", 1)` (see user/echo.c). The kernel prints the trace line right after each call returns, so the order on the console is: `hi` (the first write), `14: syscall write -> 2` (its trace line, still on the same line, because no new line was written yet), the new line (the second write) and then `14: syscall write -> 1`.

**4. Which mask traces both open (15) and close (21), and nothing else?**

2^15 + 2^21 = 32768 + 2097152 = **2129920**. Figure 10.3.4 shows that `trace 2129920 grep hello README` prints exactly `open -> 3` and `close -> 0`.

## Hand-in

The xv6 tree is committed on the `lab` branch as `Lab 10: trace system call (SYS_trace = 23)`: 9 files changed, 51 insertions.

![Figure 10.3.5](img/3-5-commit.png)
*Figure 10.3.5: The Lab 10 commit in ~/xv6-riscv*

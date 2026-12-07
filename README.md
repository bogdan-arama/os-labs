# Operating Systems – laboratory works

Bogdan Aramă, FAF-242 · Technical University of Moldova, FCIM · 2026–2027

All labs were done on Ubuntu 26.04 (VirtualBox). The xv6 labs use
[mit-pdos/xv6-riscv](https://github.com/mit-pdos/xv6-riscv) at revision `06aad25`,
built with `riscv64-linux-gnu-gcc` and run in QEMU 10.2.

| Lab | Topic | Track | What is in the folder |
|-----|-------|-------|-----------------------|
| [lab01](lab01) | The OS as a resource manager | A – Linux | `report.md`, Word report |
| [lab02](lab02) | Meet the OS you will build | B – xv6 | `sleep.c`, `Makefile`, `notes.md`, Word report |
| [lab03](lab03) | Shell, pipes and text filters | A – Linux | `oneliners.sh`, `report.sh`, Word report |
| [lab04](lab04) | The xv6 shell from the outside | B – xv6 | `sleep.c`, `args.c`, `args_linux.c`, `Makefile`, Word report |
| [lab05](lab05) | The file system with your own hands | A – Linux | `report.md` (Word report together with lab 6) |
| [lab06](lab06) | Inside the xv6 file system | B – xv6 | `mystat.c`, `find.c`, `Makefile`, `notes.md`, Word report for labs 5–6 |
| [lab07](lab07) | Processes, redirection, a pipe | A – Linux | `run.c`, `zombie.c`, `redirect.c`, `pipeline.c`, `pipeline3.c`, `report.md` |
| [lab08](lab08) | The same calls inside xv6 | B – xv6 | `run.c`, `pingpong.c`, `primes.c`, `Makefile`, `notes.md`, Word report for labs 7–8 |
| [lab09](lab09) | Watching system calls with strace | A – Linux | `syscalls.c`, `report.md` |
| [lab10](lab10) | Add a system call: trace | B – xv6 | `trace.c`, `trace.patch`, `Makefile`, `notes.md`, Word report for labs 9–10 |
| [lab11](lab11) | The race and the semaphore | A – Linux | `race.c`, `mutex.c`, `sem.c`, `order.c`, `parking.c`, `atomic.c`, `report.md` |
| [lab12](lab12) | Producer, consumer and the other tools | A – Linux | `prodcons.c`, `condvar.c`, `readers.c`, `deadlock.c` (fixed), `deadlock_original.c`, `report.md` |
| [lab13](lab13) | Semaphores in your own kernel | B – xv6 | `sem.c`, `semtest.c`, `mix.c`, `trydown.c`, `semaphores.patch`, `Makefile`, `notes.md`, Word report for labs 11–13 |
| [lab17](lab17) | Threads share memory, and race | A – Linux | `fire.c`, `fire4.c`, `report.md` |
| [lab18](lab18) | A user-level thread switch | B – xv6 | `uthread.c`, `uthread_switch.S`, `uthread.patch`, `Makefile`, `notes.md`, Word report for labs 17–18 |

Screenshots used in the reports are in each lab's `img/` folder.

## Building the xv6 programs

Copy the `.c` files of a lab into `~/xv6-riscv/user/` and the lab's `Makefile` over the one in
`~/xv6-riscv`, then:

```bash
cd ~/xv6-riscv && make qemu
```

Leave QEMU with `Ctrl-A`, then `X`.

From Lab 10 on the labs change the kernel. In `~/xv6-riscv` (branch `lab`) every lab is one commit,
and the same changes are in the `.patch` files. They apply in this order on top of the tree with the
programs and the Makefile of labs 2–8:

```bash
cd ~/xv6-riscv && git am ~/os-labs/lab10/trace.patch ~/os-labs/lab13/semaphores.patch ~/os-labs/lab18/uthread.patch
```

Lab 13 adds `kernel/sem.c` (semaphores 24–26 and the optional `sem_trydown` 27); Lab 18 adds
`user/uthread.c` and `user/uthread_switch.S` with their own link rule in the Makefile.

## Running the Linux programs

```bash
cd lab03 && cp oneliners.sh report.sh ~/os-lab3/ && cd ~/os-lab3 && chmod +x report.sh && bash oneliners.sh && ./report.sh access.log
```

```bash
cd lab07 && for f in run zombie redirect pipeline pipeline3; do gcc -Wall -Wextra -o $f $f.c; done
```

```bash
cd lab09 && gcc -Wall -Wextra -o syscalls syscalls.c && strace -e trace=openat,write,read,close ./syscalls
```

```bash
cd lab11 && for f in race mutex sem order parking atomic; do gcc -Wall -pthread -o $f $f.c; done
```

```bash
cd lab12 && for f in prodcons condvar readers deadlock; do gcc -Wall -pthread -o $f $f.c; done
```

```bash
cd lab17 && for f in fire fire4; do gcc -Wall -Wextra -pthread -o $f $f.c; done
```

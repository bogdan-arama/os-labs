# Lab 9 – Watching System Calls with strace

*Bogdan Aramă, FAF-242 · Operating Systems, UTM 2026*

## Purpose

The purpose of Lab 9 is to watch the door between a program and the kernel: the system call. `strace` prints every system call a program makes. First I read the calls of a real command (`ls -l`), then I write a small program that uses `open`, `write`, `read` and `close` directly and watch its calls, and finally I count how many calls of one kind a program makes.

## Environment

| Item | Value |
|---|---|
| Machine | VirtualBox virtual machine, 2 vCPU, 4 GiB RAM, 25 GB disk |
| Operating system | Ubuntu 26.04.1 LTS (GNOME, Wayland) |
| Kernel | Linux 7.0.0-38-generic, x86_64 |
| Shell / terminal | GNU bash, Ptyxis terminal |
| Compiler | gcc 15.2.0 |
| Tracer | strace 6.19 |

Everything is in `~/os-lab9`. `syscalls.c` is compiled with `gcc -Wall -Wextra` and gives no warning.

## Getting started

![Figure 9.0.1](img/0-1-start.png)
*Figure 9.0.1: System, compiler and strace versions, and the source file*

## Part 1. See the calls of a real command

![Figure 9.1.1](img/1-2-strace-ls-start.png)
*Figure 9.1.1: The beginning of `strace -f -e trace=openat,read,write,close ls -l`*

![Figure 9.1.2](img/1-1-strace-ls-end.png)
*Figure 9.1.2: The end of the same trace: the only write, to descriptor 1*

The trace starts with the dynamic loader: it opens `/etc/ld.so.cache` and then each shared library (`libselinux`, `libgcc_s`, `libm`, `libc`, `libpcre2-8`) and reads its 832-byte ELF header. Then `ls` reads `/proc/filesystems`, `/proc/self/maps` and its message file, opens the directory `.` and, for the long format, `/etc/nsswitch.conf`, `/etc/passwd` and `/etc/group` (to turn the UID and GID into the name `bogdan`) and the time zone files (to print the dates in local time, `Europe/Chisinau`). The `ls` of Ubuntu 26.04 is the Rust coreutils, which is why it also reads `/usr/share/coreutils/locales/...`.

![Figure 9.1.3](img/1-3-count.png)
*Figure 9.1.3: Counting the calls of one ls -l*

With only these four calls traced, one `ls -l` makes 86 system calls (87 lines minus the `+++ exited` line): 34 `close`, 31 `openat`, 20 `read` and a single `write`. With every call counted (`strace -c`) it is 262 system calls, 14 of which return an error (for example the `openat` of a missing locale file, `ENOENT`). So a "simple" `ls -l` of a folder with one file costs about 260 trips into the kernel.

**Which system call does ls use to print to the screen? To which descriptor does it write?**

`write`, on descriptor 1 (standard output): `write(1, "total 4\n-rw-r--r-- 1 bogdan bogd"..., 64) = 64`. The whole listing goes out in one `write` of 64 bytes, because `ls` collects its output in a buffer and gives it to the kernel at the end. Descriptor 1 is the terminal (`/dev/pts/0`) here, which is why the text appears between the arguments of the traced call. strace itself writes its lines to descriptor 2 (stderr), so the two streams mix on the screen.

## Part 2. A program that calls the kernel directly

![Figure 9.2.1](img/2-1-syscalls-c-a.png)
*Figure 9.2.1: syscalls.c (first part)*

![Figure 9.2.2](img/2-2-syscalls-c-b.png)
*Figure 9.2.2: syscalls.c (end)*

![Figure 9.2.3](img/2-3-syscalls-run.png)
*Figure 9.2.3: Compiling and running syscalls*

The output is exactly the expected one: `open returned descriptor 3`, `write sent 14 bytes`, `read got 14 bytes: hello, kernel`. The file `note.txt` really exists afterwards, with 14 bytes and mode `-rw-r--r--` (0644 asked, the umask removed nothing).

![Figure 9.2.4](img/2-4-syscalls-strace.png)
*Figure 9.2.4: The same program seen from outside with strace*

After the loader lines (`ld.so.cache`, `libc.so.6`) my six calls appear one to one: `openat(AT_FDCWD, "note.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644) = 3`, `write(3, "hello, kernel\n", 14) = 14`, `close(3) = 0`, `openat(AT_FDCWD, "note.txt", O_RDONLY) = 3`, `read(3, "hello, kernel\n", 63) = 14`, `close(3) = 0`. Two details: the C function `open` becomes the system call `openat` with `AT_FDCWD` (relative to the current directory), and each `printf` also becomes a `write(1, ...)` in between, because on a terminal stdout is line-buffered and every `\n` sends the line to the kernel.

![Figure 9.2.5](img/2-5-fd-012.png)
*Figure 9.2.5: The descriptors a process already has when it starts*

**The descriptor returned by the first openat is 3, not 0, 1 or 2. Why are those three already taken?**

Every process inherits three open descriptors from its parent (here bash): 0 is standard input, 1 standard output and 2 standard error. `ls -l /proc/self/fd` shows that in my terminal all three point to the terminal `/dev/pts/0`. The kernel always gives the lowest free number, so the first file the program opens gets 3. After `close(3)` the number is free again, which is why the second `openat` also returns 3.

## Part 3. Count one kind of call

`strace -c` does not print the calls, it counts them and prints a table at the end. Together with `-e trace=write` it counts only one kind of call.

![Figure 9.3.1](img/3-1-count-write.png)
*Figure 9.3.1: syscalls makes 4 write calls on the terminal, but only 2 into a file*

![Figure 9.3.2](img/3-2-count-ls.png)
*Figure 9.3.2: Where the 2 writes come from, and 237 lines of ls -l /etc in 3 writes*

On the terminal `./syscalls` makes **4** `write` calls: one to `note.txt` and three for the three `printf` lines. With the output redirected to `out.txt` it makes only **2**: `write(3, "hello, kernel\n", 14)` and a single `write(1, "open returned descriptor 3\nwrite"..., 80)` at the very end. The program is the same; the C library looks at descriptor 1, and when it is not a terminal it switches from line buffering to full buffering and sends all 80 bytes in one call when the program exits.

`ls -l /etc` prints 237 lines, but with the output sent to `/dev/null` it needs only **3** `write` calls. A system call is expensive compared to a normal function call (the CPU has to switch to kernel mode and back), so programs collect the bytes in a buffer and cross the door as rarely as possible.

## Conclusions

strace makes the system call interface visible. Even a trivial command like `ls -l` makes about 260 system calls, most of them before it does any real work: the loader opens and reads the libraries, then `ls` reads configuration files to turn numbers (UID, GID, time) into text. The output itself goes out through one `write` on descriptor 1.

My own program showed that the C functions `open`, `write`, `read` and `close` are thin wrappers around system calls with the same names (`open` becomes `openat`), that the kernel hands out the lowest free descriptor (3, because 0, 1 and 2 are inherited from the shell) and that `printf` is not a system call at all: it only fills a buffer, and the C library decides when to empty it with `write`, after every line on a terminal and once at the end when the output is a file.

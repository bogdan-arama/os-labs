// trydown.c: sem_trydown never sleeps (optional part of Lab 13).
// It takes a unit if there is one (returns 0), otherwise returns -1 at once.
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  sem_init(4, 1);                                     // one unit
  printf("trydown 1: %d\n", sem_trydown(4));          // 1 -> 0: success
  printf("trydown 2: %d\n", sem_trydown(4));          // 0: no sleep, -1
  sem_up(4);                                          // give the unit back
  printf("after sem_up, trydown 3: %d\n", sem_trydown(4));
  printf("bad id: %d\n", sem_trydown(99));
  exit(0);
}

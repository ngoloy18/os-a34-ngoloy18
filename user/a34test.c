#include "kernel/types.h"
#include "kernel/vmstat.h"
#include "user/user.h"
#include "user/uthread.h"

static struct mutex lock;
static int counter;
static int order[32];
static int order_count;

static void
check(int ok, char *message)
{
  if (!ok) {
    printf("FAIL: %s\n", message);
    exit(1);
  }

  printf("PASS: %s\n", message);
}

static void
worker(void *arg)
{
  int id = thread_self();

  order[order_count++] = id;
  thread_yield();
  order[order_count++] = id;
}

static void
mutex_worker(void *arg)
{
  for (int i = 0; i < 10; i++) {
    mutex_lock(&lock);

    int value = counter;
    thread_yield();
    counter = value + 1;

    mutex_unlock(&lock);
    thread_yield();
  }
}

int
main(void)
{
  struct vmstat a, b, c;

  printf("\n=== PAGE TABLE TESTS ===\n");

  check(vmstat(&a) == 0, "vmstat syscall");

  check(a.resident + a.lazy ==
        (a.sz + 4095) / 4096,
        "resident + lazy accounting");

  check(a.ptpages > 0, "page table page count");
  check(a.freepages > 0, "free physical page count");

  volatile char *mem = sbrklazy(3 * 4096);

  check(mem != (char *)-1, "lazy allocation");
  check(vmstat(&b) == 0, "vmstat after lazy allocation");
  check(b.lazy == a.lazy + 3, "three lazy pages");

  mem[0] = 1;
  mem[4096] = 2;

  check(vmstat(&c) == 0, "vmstat after page faults");
  check(c.resident == b.resident + 2,
        "two resident pages added");
  check(c.lazy == b.lazy - 2,
        "two lazy pages resolved");

  check(vmstat((struct vmstat *)-1) == -1,
        "invalid vmstat pointer");

  printf("\n=== THREAD TESTS ===\n");

  thread_init();

  check(thread_self() == 0, "main thread ID");

  int t1 = thread_create(worker, 0);
  int t2 = thread_create(worker, 0);

  check(t1 == 1 && t2 == 2, "thread creation");
  check(order_count == 0, "cooperative scheduling");

  check(thread_join(t1) == 0, "join thread 1");
  check(thread_join(t2) == 0, "join thread 2");

  check(order_count == 4 &&
        order[0] == 1 && order[1] == 2 &&
        order[2] == 1 && order[3] == 2,
        "round-robin scheduling");

  check(thread_join(0) == -1, "reject self join");
  check(thread_join(99) == -1, "reject invalid thread");
  check(thread_join(t1) == -1, "reject joined thread");

  int ids[7];

  for (int i = 0; i < 7; i++)
    ids[i] = thread_create(worker, 0);

  int valid = 1;

  for (int i = 0; i < 7; i++) {
    if (ids[i] != i + 1)
      valid = 0;
  }

  check(valid, "seven worker slots");
  check(thread_create(worker, 0) == -1, "thread limit");

  for (int i = 0; i < 7; i++)
    check(thread_join(ids[i]) == 0, "join and free slot");

  printf("\n=== MUTEX TESTS ===\n");

  lock.locked = 0;
  counter = 0;

  t1 = thread_create(mutex_worker, 0);
  t2 = thread_create(mutex_worker, 0);

  check(t1 == 1 && t2 == 2, "thread slot reuse");

  check(thread_join(t1) == 0, "join mutex worker 1");
  check(thread_join(t2) == 0, "join mutex worker 2");

  check(counter == 20, "mutex protects shared counter");

  printf("\nALL A34 SMOKE TESTS PASSED!\n");

  exit(0);
}

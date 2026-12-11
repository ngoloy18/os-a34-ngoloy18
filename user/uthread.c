#include "kernel/types.h"
#include "user/user.h"
#include "user/uthread.h"

#define MAX_THREADS 8
#define STACK_SIZE 8192

#define UNUSED 0
#define RUNNABLE 1
#define ZOMBIE 2

struct context {
  uint64 ra;
  uint64 sp;
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};

struct thread {
  int state;
  void *stack;
  void (*fn)(void *);
  void *arg;
  struct context ctx;
};

static struct thread threads[MAX_THREADS];
static int current;

extern void thread_switch(struct context *old,
                          struct context *new);

static void
thread_start(void)
{
  threads[current].fn(threads[current].arg);
  thread_exit();
}

void
thread_init(void)
{
  memset(threads, 0, sizeof(threads));
  current = 0;
  threads[0].state = RUNNABLE;
}

int
thread_self(void)
{
  return current;
}

int
thread_create(void (*fn)(void *), void *arg)
{
  if (fn == 0)
    return -1;

  for (int i = 1; i < MAX_THREADS; i++) {
    struct thread *t = &threads[i];

    if (t->state != UNUSED)
      continue;

    void *stack = malloc(STACK_SIZE + 15);

    if (stack == 0)
      return -1;

    memset(t, 0, sizeof(*t));

    t->stack = stack;
    t->fn = fn;
    t->arg = arg;

    uint64 top = (uint64)stack + STACK_SIZE + 15;
    top &= ~15ULL;

    t->ctx.sp = top;
    t->ctx.ra = (uint64)thread_start;

    t->state = RUNNABLE;

    return i;
  }

  return -1;
}

void
thread_yield(void)
{
  int old = current;

  for (int offset = 1; offset < MAX_THREADS; offset++) {
    int next = (old + offset) % MAX_THREADS;

    if (threads[next].state == RUNNABLE) {
      current = next;

      thread_switch(&threads[old].ctx,
                    &threads[next].ctx);

      return;
    }
  }
}

void
thread_exit(void)
{
  threads[current].state = ZOMBIE;

  thread_yield();

  exit(0);
}

int
thread_join(int tid)
{
  if (tid < 0 || tid >= MAX_THREADS ||
      tid == current ||
      threads[tid].state == UNUSED)
    return -1;

  while (threads[tid].state != ZOMBIE) {
    thread_yield();

    if (threads[tid].state == UNUSED)
      return -1;
  }

  if (threads[tid].stack != 0)
    free(threads[tid].stack);

  memset(&threads[tid], 0, sizeof(threads[tid]));

  return 0;
}

void
mutex_lock(struct mutex *m)
{
  while (__sync_lock_test_and_set(&m->locked, 1))
    thread_yield();
}

void
mutex_unlock(struct mutex *m)
{
  __sync_lock_release(&m->locked);
}

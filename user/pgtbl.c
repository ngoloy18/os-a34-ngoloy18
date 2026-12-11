#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  exit(vmprint() < 0 ? 1 : 0);
}

// PROGRAM [ARGUMENT]...
//
// Runs a whole program, whose output goes nowhere, and prints how many nanoseconds go by from when it starts until it ends, and how many KiB
// of memory it has at once, at the most. It is small because the system counts, for each program, what the one that starts it has.
#include <stdint.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static uint64_t now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000000 + (uint64_t)t.tv_nsec;
}

int main(int argc, char **argv) {
  if (argc < 2) return 2;
  uint64_t start = now();
  pid_t child = fork();
  if (child == 0) {
    if (freopen("/dev/null", "w", stdout)) execv(argv[1], argv + 1);
    perror(argv[1]);
    _exit(127);
  }
  int status;
  struct rusage used;
  if (child < 0 || wait4(child, &status, 0, &used) < 0) {
    perror(argv[1]);
    return 1;
  }
  uint64_t spent = now() - start;
  if (status != 0) return 1;
  printf("%llu %ld\n", (unsigned long long)spent, used.ru_maxrss);
  return 0;
}

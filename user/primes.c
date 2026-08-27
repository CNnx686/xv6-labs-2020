#include "kernel/types.h"
#include "user/user.h"

static void
sieve(int left)
{
  int prime, number, right[2], pid;

  if(read(left, &prime, sizeof(prime)) != sizeof(prime)){
    close(left);
    exit(0);
  }
  printf("prime %d\n", prime);
  if(pipe(right) < 0){
    fprintf(2, "primes: pipe failed\n");
    exit(1);
  }
  pid = fork();
  if(pid < 0){
    fprintf(2, "primes: fork failed\n");
    exit(1);
  }
  if(pid == 0){
    close(left);
    close(right[1]);
    sieve(right[0]);
  }

  close(right[0]);
  while(read(left, &number, sizeof(number)) == sizeof(number)){
    if(number % prime != 0 && write(right[1], &number, sizeof(number)) != sizeof(number)){
      fprintf(2, "primes: write failed\n");
      break;
    }
  }
  close(left);
  close(right[1]);
  wait(0);
  exit(0);
}

int
main(int argc, char *argv[])
{
  int numbers[2], pid, i;

  if(pipe(numbers) < 0){
    fprintf(2, "primes: pipe failed\n");
    exit(1);
  }
  pid = fork();
  if(pid < 0){
    fprintf(2, "primes: fork failed\n");
    exit(1);
  }
  if(pid == 0){
    close(numbers[1]);
    sieve(numbers[0]);
  }

  close(numbers[0]);
  for(i = 2; i <= 35; i++)
    write(numbers[1], &i, sizeof(i));
  close(numbers[1]);
  wait(0);
  exit(0);
}

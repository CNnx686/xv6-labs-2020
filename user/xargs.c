#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

static void
run(char *line, int argc, char *argv[])
{
  char *args[MAXARG];
  char *p;
  int i, n, pid;

  n = 0;
  for(i = 1; i < argc; i++)
    args[n++] = argv[i];

  p = line;
  while(*p){
    while(*p == ' ' || *p == '\t')
      p++;
    if(*p == 0)
      break;
    if(n >= MAXARG - 1){
      fprintf(2, "xargs: too many arguments\n");
      exit(1);
    }
    args[n++] = p;
    while(*p && *p != ' ' && *p != '\t')
      p++;
    if(*p)
      *p++ = 0;
  }
  if(n == argc - 1)
    return;
  args[n] = 0;

  pid = fork();
  if(pid < 0){
    fprintf(2, "xargs: fork failed\n");
    exit(1);
  }
  if(pid == 0){
    exec(args[0], args);
    fprintf(2, "xargs: exec %s failed\n", args[0]);
    exit(1);
  }
  wait(0);
}

int
main(int argc, char *argv[])
{
  char buf[512], ch;
  int n;

  if(argc < 2){
    fprintf(2, "Usage: xargs command [args ...]\n");
    exit(1);
  }

  n = 0;
  while(read(0, &ch, 1) == 1){
    if(ch == '\n'){
      buf[n] = 0;
      run(buf, argc, argv);
      n = 0;
    } else {
      if(n >= sizeof(buf) - 1){
        fprintf(2, "xargs: input line too long\n");
        exit(1);
      }
      buf[n++] = ch;
    }
  }
  if(n > 0){
    buf[n] = 0;
    run(buf, argc, argv);
  }
  exit(0);
}

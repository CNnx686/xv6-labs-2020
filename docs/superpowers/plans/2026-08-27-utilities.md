# Utilities Lab Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use `executing-plans` to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Complete every required MIT 6.S081 2020 utilities exercise, retain passing test evidence, and produce a truthful Chinese report that is updated with each completed function.

**Architecture:** Each exercise is a standalone xv6 user program in `user/`; `Makefile` registers it in `UPROGS` for inclusion in `fs.img`. `reports/utilities-report.md` is one Chinese evidence ledger: every program's source change, focused grader result, manual xv6 output, and screenshot are recorded in the same commit. The original MIT remote remains `origin`; the personal GitHub remote is named `github`.

**Tech Stack:** xv6-labs-2020 `util` codebase; C; RISC-V cross compiler; QEMU; GNU Make; Python grader; Git; GitHub.

---

## File structure

| Path | Responsibility |
| --- | --- |
| `user/sleep.c` | Existing required sleep user program. |
| `user/pingpong.c` | Parent/child one-byte two-pipe exchange. |
| `user/primes.c` | Recursive concurrent pipe prime sieve for 2 through 35. |
| `user/find.c` | Recursive directory-tree name search. |
| `user/xargs.c` | One-command-per-input-line executor. |
| `Makefile` | Adds every user executable to `UPROGS`. |
| `reports/utilities-report.md` | Chinese lab report and test evidence. |
| `reports/assets/utilities/*.png` | Actual terminal screenshots referenced by the report. |
| `time.txt` | One truthful integer: total hours spent on this lab. |

### Task 1: Establish the Chinese report and backfill `sleep`

**Files:**
- Create: `reports/utilities-report.md`
- Create: `reports/assets/utilities/01-sleep-grade.png`
- Create: `reports/assets/utilities/01-sleep-qemu.png`
- Test: `./grade-lab-util sleep`

- [ ] **Step 1: Re-run the existing focused `sleep` test and capture the result.**

Run:

```bash
cd ~/xv6-labs-2020
mkdir -p reports/assets/utilities
./grade-lab-util sleep
```

Expected: the three labels `sleep, no arguments`, `sleep, returns`, and
`sleep, makes syscall` all end in `OK`. Save a screenshot as
`reports/assets/utilities/01-sleep-grade.png`.

- [ ] **Step 2: Capture the manual xv6 evidence.**

Run:

```bash
make qemu
```

At the xv6 `$` prompt, run:

```sh
sleep
sleep 10
```

Expected: the first command prints `Usage: sleep ticks`; the second returns to
the prompt after a short pause. Save the terminal screenshot as
`reports/assets/utilities/01-sleep-qemu.png`, then leave QEMU with `Ctrl-A`,
then `X`.

- [ ] **Step 3: Write the Chinese report foundation and the `sleep` section.**

Create `reports/utilities-report.md` with this exact initial structure; replace
only the bracketed GitHub URL after the verified push in Task 7.

```markdown
# xv6 Utilities 实验报告

## 1. 实验概述

本实验基于 MIT 6.S081 2020 的 xv6-labs-2020 `util` 分支，目标是通过
编写五个用户态程序熟悉 xv6 的进程、管道、目录遍历、文件描述符和 `exec`
接口。

## 2. 实验环境

- Windows WSL2：Ubuntu 24.04
- xv6 目录：`/home/cnnx686/xv6-labs-2020`
- 模拟器：QEMU 8.2.2
- 交叉编译器：riscv64-linux-gnu-gcc 13.3.0
- Git 分支：`solution-util`
- GitHub 仓库：尚未创建；完成首次推送后填写真实链接。

## 3. 完成情况

| 功能 | 源文件 | focused grader | 手动验证 | 状态 |
| --- | --- | --- | --- | --- |
| sleep | `user/sleep.c` | 通过 | 已记录 | 已完成 |
| pingpong | `user/pingpong.c` | 未开始 | 未开始 | 未开始 |
| primes | `user/primes.c` | 未开始 | 未开始 | 未开始 |
| find | `user/find.c` | 未开始 | 未开始 | 未开始 |
| xargs | `user/xargs.c` | 未开始 | 未开始 | 未开始 |

## 4. sleep

### 4.1 目标

实现用户态命令 `sleep ticks`，将字符串参数用 `atoi` 转换为整数，并通过
xv6 已有的 `sleep` 系统调用暂停指定 tick 数；缺少参数时输出用法提示。

### 4.2 实现说明

程序位于 `user/sleep.c`，包含 `kernel/types.h` 和 `user/user.h`。当
`argc != 2` 时，它向标准错误输出 `Usage: sleep ticks` 并以状态码 1
退出；否则调用 `sleep(atoi(argv[1]))`，随后调用 `exit(0)`。`Makefile`
中的 `$U/_sleep\\` 使该程序被写入 xv6 的初始文件系统。

### 4.3 测试结果

执行 `./grade-lab-util sleep` 后，`sleep, no arguments`、`sleep, returns`
和 `sleep, makes syscall` 三项均通过。见图 1。

![图 1：sleep focused grader](assets/utilities/01-sleep-grade.png)

在 xv6 中执行 `sleep` 会输出用法提示；执行 `sleep 10` 会在短暂等待后
返回 shell。见图 2。

![图 2：sleep 手动测试](assets/utilities/01-sleep-qemu.png)

### 4.4 问题与收获

本功能直接复用了内核已经提供的 `sys_sleep`，用户程序只负责命令行参数
校验、字符串到整数的转换和系统调用。由此可以看出 xv6 的用户态接口由
头文件声明和系统调用桩连接到内核实现。
```

- [ ] **Step 4: Verify report links and commit the report backfill.**

Run:

```bash
git diff --check
git add reports/utilities-report.md reports/assets/utilities/01-sleep-grade.png reports/assets/utilities/01-sleep-qemu.png
git commit -m "docs(util): document sleep results"
```

Expected: no whitespace errors and one commit containing only genuine
`sleep` evidence and its Chinese report section.

### Task 2: Implement and document `pingpong`

**Files:**
- Create: `user/pingpong.c`
- Modify: `Makefile` — append `$U/_pingpong\\` in `UPROGS`
- Modify: `reports/utilities-report.md`
- Create: `reports/assets/utilities/02-pingpong-grade.png`
- Create: `reports/assets/utilities/02-pingpong-qemu.png`
- Test: `./grade-lab-util pingpong`

- [ ] **Step 1: Obtain the red baseline.**

Run:

```bash
./grade-lab-util pingpong
```

Expected: failure containing `exec pingpong failed`, because the program does
not yet exist.

- [ ] **Step 2: Add the minimal two-pipe implementation.**

Create `user/pingpong.c`:

```c
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int p2c[2], c2p[2];
  int pid;
  char byte = 'x';

  if(pipe(p2c) < 0 || pipe(c2p) < 0){
    fprintf(2, "pingpong: pipe failed\\n");
    exit(1);
  }
  pid = fork();
  if(pid < 0){
    fprintf(2, "pingpong: fork failed\\n");
    exit(1);
  }
  if(pid == 0){
    close(p2c[1]);
    close(c2p[0]);
    if(read(p2c[0], &byte, 1) != 1){
      fprintf(2, "pingpong: child read failed\\n");
      exit(1);
    }
    printf("%d: received ping\\n", getpid());
    if(write(c2p[1], &byte, 1) != 1){
      fprintf(2, "pingpong: child write failed\\n");
      exit(1);
    }
    close(p2c[0]);
    close(c2p[1]);
    exit(0);
  }

  close(p2c[0]);
  close(c2p[1]);
  if(write(p2c[1], &byte, 1) != 1){
    fprintf(2, "pingpong: parent write failed\\n");
    exit(1);
  }
  if(read(c2p[0], &byte, 1) != 1){
    fprintf(2, "pingpong: parent read failed\\n");
    exit(1);
  }
  printf("%d: received pong\\n", getpid());
  close(p2c[1]);
  close(c2p[0]);
  wait(0);
  exit(0);
}
```

Add this line in the existing `UPROGS` list in `Makefile`:

```make
	$U/_pingpong\\
```

- [ ] **Step 3: Run focused and manual verification.**

Run:

```bash
./grade-lab-util pingpong
make qemu
```

At the xv6 prompt run `pingpong`. Expected output has exactly one
`<pid>: received ping` line, one `<pid>: received pong` line, and then the
prompt. Save real screenshots under the two `02-pingpong-*.png` paths.

- [ ] **Step 4: Add the Chinese `## 5. pingpong` report section and commit.**

Document the two directional pipe descriptors, which ends each process closes,
why reading one byte synchronizes the output order, the focused grader result,
the manual output, and the two screenshots. Change the completion table row
to `通过` / `已记录` / `已完成`.

Run:

```bash
git diff --check
git add user/pingpong.c Makefile reports
git commit -m "feat(util): add pingpong command"
```

### Task 3: Implement and document `primes`

**Files:**
- Create: `user/primes.c`
- Modify: `Makefile` — append `$U/_primes\\` in `UPROGS`
- Modify: `reports/utilities-report.md`
- Create: `reports/assets/utilities/03-primes-grade.png`
- Create: `reports/assets/utilities/03-primes-qemu.png`
- Test: `./grade-lab-util primes`

- [ ] **Step 1: Obtain the red baseline.**

Run `./grade-lab-util primes`.

Expected: failure containing `exec primes failed`.

- [ ] **Step 2: Implement the lazy recursive sieve.**

Create `user/primes.c`:

```c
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
  printf("prime %d\\n", prime);
  if(pipe(right) < 0){
    fprintf(2, "primes: pipe failed\\n");
    exit(1);
  }
  pid = fork();
  if(pid < 0){
    fprintf(2, "primes: fork failed\\n");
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
      fprintf(2, "primes: write failed\\n");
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
    fprintf(2, "primes: pipe failed\\n");
    exit(1);
  }
  pid = fork();
  if(pid < 0){
    fprintf(2, "primes: fork failed\\n");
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
```

Append to `UPROGS`:

```make
	$U/_primes\\
```

- [ ] **Step 3: Verify the pipeline and preserve evidence.**

Run:

```bash
./grade-lab-util primes
make qemu
```

At the xv6 prompt run `primes`. Expected lines are `prime 2`, `prime 3`,
`prime 5`, `prime 7`, `prime 11`, `prime 13`, `prime 17`, `prime 19`,
`prime 23`, `prime 29`, and `prime 31`, followed by the prompt. Capture real
grader and QEMU screenshots with the `03-primes-*` names.

- [ ] **Step 4: Add the Chinese `## 6. primes` report section and commit.**

Explain the first integer becoming one stage's prime, integer-sized pipe
messages, filtering multiples, EOF after closing write ends, and one `wait(0)`
per stage to ensure the pipeline fully terminates. Update the completion table.

Run:

```bash
git diff --check
git add user/primes.c Makefile reports
git commit -m "feat(util): add primes command"
```

### Task 4: Implement and document `find`

**Files:**
- Create: `user/find.c`
- Modify: `Makefile` — append `$U/_find\\` in `UPROGS`
- Modify: `reports/utilities-report.md`
- Create: `reports/assets/utilities/04-find-grade.png`
- Create: `reports/assets/utilities/04-find-qemu.png`
- Test: `./grade-lab-util find`

- [ ] **Step 1: Obtain the red baseline.**

Run `./grade-lab-util find`.

Expected: failures containing `exec find failed`.

- [ ] **Step 2: Implement recursive directory traversal.**

Create `user/find.c`:

```c
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fs.h"
#include "user/user.h"

static char*
lastpart(char *path)
{
  char *p = path + strlen(path);

  while(p > path && *(p - 1) != '/')
    p--;
  return p;
}

static void
find(char *path, char *target)
{
  char buf[512], *p;
  int fd;
  struct dirent de;
  struct stat st;

  if((fd = open(path, 0)) < 0){
    fprintf(2, "find: cannot open %s\\n", path);
    return;
  }
  if(fstat(fd, &st) < 0){
    fprintf(2, "find: cannot stat %s\\n", path);
    close(fd);
    return;
  }
  if(strcmp(lastpart(path), target) == 0)
    printf("%s\\n", path);
  if(st.type != T_DIR){
    close(fd);
    return;
  }
  if(strlen(path) + 1 + DIRSIZ + 1 > sizeof(buf)){
    fprintf(2, "find: path too long\\n");
    close(fd);
    return;
  }

  strcpy(buf, path);
  p = buf + strlen(buf);
  *p++ = '/';
  while(read(fd, &de, sizeof(de)) == sizeof(de)){
    if(de.inum == 0)
      continue;
    memmove(p, de.name, DIRSIZ);
    p[DIRSIZ] = 0;
    if(strcmp(p, ".") == 0 || strcmp(p, "..") == 0)
      continue;
    find(buf, target);
  }
  close(fd);
}

int
main(int argc, char *argv[])
{
  if(argc != 3){
    fprintf(2, "Usage: find path name\\n");
    exit(1);
  }
  find(argv[1], argv[2]);
  exit(0);
}
```

Append to `UPROGS`:

```make
	$U/_find\\
```

- [ ] **Step 3: Verify focused tests and the official example.**

Run:

```bash
./grade-lab-util find
make clean
make qemu
```

At the xv6 prompt run:

```sh
echo > b
mkdir a
echo > a/b
find . b
```

Expected paths include `./b` and `./a/b`. Save actual focused-grader and QEMU
screenshots as `04-find-grade.png` and `04-find-qemu.png`.

- [ ] **Step 4: Add the Chinese `## 7. find` report section and commit.**

Explain `open`/`fstat`, fixed-size `struct dirent.name`, copying directory
names into a NUL-terminated path buffer, `strcmp` rather than `==`, and why
skipping `.` and `..` prevents infinite recursion. Update the completion table.

Run:

```bash
git diff --check
git add user/find.c Makefile reports
git commit -m "feat(util): add find command"
```

### Task 5: Implement and document `xargs`

**Files:**
- Create: `user/xargs.c`
- Modify: `Makefile` — append `$U/_xargs\\` in `UPROGS`
- Modify: `reports/utilities-report.md`
- Create: `reports/assets/utilities/05-xargs-grade.png`
- Create: `reports/assets/utilities/05-xargs-qemu.png`
- Test: `./grade-lab-util xargs`

- [ ] **Step 1: Obtain the red baseline.**

Run `./grade-lab-util xargs`.

Expected: failure caused by the absent `xargs` executable.

- [ ] **Step 2: Implement one child command per input line.**

Create `user/xargs.c`:

```c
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
    while(*p == ' ' || *p == '\\t')
      p++;
    if(*p == 0)
      break;
    if(n >= MAXARG - 1){
      fprintf(2, "xargs: too many arguments\\n");
      exit(1);
    }
    args[n++] = p;
    while(*p && *p != ' ' && *p != '\\t')
      p++;
    if(*p)
      *p++ = 0;
  }
  if(n == argc - 1)
    return;
  args[n] = 0;

  pid = fork();
  if(pid < 0){
    fprintf(2, "xargs: fork failed\\n");
    exit(1);
  }
  if(pid == 0){
    exec(args[0], args);
    fprintf(2, "xargs: exec %s failed\\n", args[0]);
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
    fprintf(2, "Usage: xargs command [args ...]\\n");
    exit(1);
  }

  n = 0;
  while(read(0, &ch, 1) == 1){
    if(ch == '\\n'){
      buf[n] = 0;
      run(buf, argc, argv);
      n = 0;
    } else {
      if(n >= sizeof(buf) - 1){
        fprintf(2, "xargs: input line too long\\n");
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
```

Append to `UPROGS`:

```make
	$U/_xargs\\
```

- [ ] **Step 3: Verify the grader and official shell-script example.**

Run:

```bash
./grade-lab-util xargs
make clean
make qemu
```

At the xv6 prompt run:

```sh
sh < xargstest.sh
```

Expected: three `hello` lines appear (the shell may also print several `$`
prompts because it is reading a script). Capture real screenshots as
`05-xargs-grade.png` and `05-xargs-qemu.png`.

- [ ] **Step 4: Add the Chinese `## 8. xargs` report section and commit.**

Explain character-by-character input, newline boundaries, splitting the input
line on spaces/tabs, preserving the original command arguments, terminating
the `exec` vector with a null pointer, and `wait(0)` before processing the
next line. Explicitly state that quote parsing and batching multiple lines are
outside the official required scope. Update the completion table.

Run:

```bash
git diff --check
git add user/xargs.c Makefile reports
git commit -m "feat(util): add xargs command"
```

### Task 6: Final grading, truthful time record, and report conclusion

**Files:**
- Create: `time.txt`
- Modify: `reports/utilities-report.md`
- Test: `make grade`

- [ ] **Step 1: Obtain the author's actual time total before creating `time.txt`.**

Ask the author for the truthful total number of hours spent on this lab. Create
`time.txt` only after receiving that integer. The file must contain precisely
that decimal integer followed by one newline; do not estimate or invent it.

- [ ] **Step 2: Run the complete official grader.**

Run:

```bash
make grade
```

Expected: all 100 points pass: `sleep` (20), `pingpong` (20), `primes` (20),
`find` (20), `xargs` (19), and `time` (1). Save the final terminal screenshot
as `reports/assets/utilities/06-make-grade.png`.

- [ ] **Step 3: Complete the Chinese report conclusion.**

Append these sections, populated only with actual command results and commits:

```markdown
## 9. 总体测试结果

`make grade` 已通过全部 100 分测试，完整控制台输出见图 11。

![图 11：make grade 最终结果](assets/utilities/06-make-grade.png)

## 10. 实验总结

本实验依次使用了系统调用、父子进程、管道、递归目录遍历和 `exec`。其中，
关闭不需要的文件描述符、等待子进程结束、正确处理固定长度目录项，以及构造
以空指针结尾的参数数组，是保证程序正确性的关键。

## 11. 提交检查清单

- [ ] 五个 focused grader 均通过。
- [ ] `make grade` 获得 100/100。
- [ ] `time.txt` 为真实投入时间的整数。
- [ ] 所有截图均为本机实际运行结果。
- [ ] GitHub 链接已在首次成功推送后填写。
```

Only append this text after the actual 100-point result exists. Change all five
completion-table rows to `通过` / `已记录` / `已完成`.

- [ ] **Step 4: Validate the final local state and commit it.**

Run:

```bash
git diff --check
git status --short
git add time.txt reports
git commit -m "docs(util): complete Chinese lab report"
git status --short
```

Expected: no whitespace errors, a commit with only true final evidence, and a
clean working tree.

### Task 7: Configure the separate GitHub remote and publish the verified repository

**Files:**
- Modify: `reports/utilities-report.md` — replace the no-link statement only after push succeeds
- Test: `git ls-remote github`

- [ ] **Step 1: Create the empty public GitHub repository after action-time confirmation.**

In the already logged-in `CNnx686` GitHub account, create exactly one empty
public repository named `xv6-labs-2020` with description `MIT 6.S081 2020 xv6
lab solutions and reports.`. Do not initialize a README, `.gitignore`, or
license. Confirm the resulting URL is exactly:

```text
https://github.com/CNnx686/xv6-labs-2020
```

- [ ] **Step 2: Add a distinct personal remote and push the completed branch.**

Run:

```bash
cd ~/xv6-labs-2020
git remote add github https://github.com/CNnx686/xv6-labs-2020.git
git push -u github solution-util:main
git ls-remote --heads github main
```

Expected: `origin` remains the MIT course URL; `github` points to the personal
repository; the last command prints a commit hash for `refs/heads/main`.

- [ ] **Step 3: Insert the verified URL into the Chinese report and commit/push.**

Replace the GitHub line in `## 2. 实验环境` with:

```markdown
- GitHub 仓库：https://github.com/CNnx686/xv6-labs-2020
```

Then run:

```bash
git add reports/utilities-report.md
git commit -m "docs(util): add repository link"
git push
git status --short
```

Expected: the local `solution-util` branch is clean and the report link opens
the repository containing the committed source and evidence.

## Final acceptance checklist

- [ ] `user/sleep.c`, `user/pingpong.c`, `user/primes.c`, `user/find.c`, and
  `user/xargs.c` are all present and listed in `UPROGS`.
- [ ] `make grade` passes every utility and time test.
- [ ] `reports/utilities-report.md` is entirely Chinese except for commands,
  filenames, and required program output.
- [ ] Every referenced image exists in `reports/assets/utilities/` and depicts
  real local execution.
- [ ] The MIT `origin` remote is unchanged and the personal `github` remote
  points to the verified public repository.

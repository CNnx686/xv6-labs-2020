# xv6 Utilities 实验报告

## 1. 实验信息

| 项目 | 内容 |
| --- | --- |
| 实验名称 | MIT 6.S081 2020：Utilities（Xv6 and Unix utilities） |
| 实验范围 | 官方基础任务：`sleep`、`pingpong`、`primes`、`find`、`xargs` |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020>（仓库已创建，本地结果待首次推送） |
| Linux 环境 | WSL2 + Ubuntu 24.04 |
| 模拟器 | QEMU 8.2.2 |
| RISC-V 工具链 | `riscv64-linux-gnu-gcc` 13.3.0 |
| 实际投入时间 | 8 小时（见 `time.txt`） |

### 1.1 报告说明

本报告依据 MIT 6.S081 2020 Utilities 实验说明、课程项目要求和本机实际执行记录撰写。课程项目要求报告给出实验过程、分析、截图及项目仓库链接；因此，本文保留了实际启动截图、实际 xv6 shell 输出和官方评分结果。文中没有把可选的 `uptime` 挑战计入完成项，也没有补造截图、性能数据或故障记录。

## 2. 实验目的与任务

本实验在不修改 xv6 内核的前提下，实现五个用户态程序，从而熟悉用户程序如何通过系统调用接口使用内核功能。

1. 理解命令行参数、`exit` 与用户态系统调用包装；
2. 使用 `fork`、`pipe`、`read`、`write` 和 `wait` 完成进程间通信；
3. 认识关闭无用文件描述符和 EOF 对管道程序正确终止的重要性；
4. 通过目录项遍历理解 xv6 文件系统的简单接口；
5. 通过构造 `exec` 的参数数组理解用户态程序替换过程。

## 3. 实验环境、启动与验证方法

实验源码位于 WSL 的 `/home/cnnx686/xv6-labs-2020`。每个程序均在 `Makefile` 的 `UPROGS` 中登记；构建时它们会被写入 xv6 的初始文件系统 `fs.img`，随后可在 QEMU 启动的 xv6 shell 中执行。

图 1 是本机实际启动记录：QEMU 已进入 xv6 shell，并成功执行 `ls`。该图用于证明环境、内核和 shell 可以正常运行；各个程序是否满足题目要求则以后面的手动输出和官方评分结果为准。

![图 1：xv6 成功启动并在 shell 中执行 ls](assets/utilities/01-xv6-boot.png)

验证采用两层方式：先对单项运行 `./grade-lab-util <任务名>`，再运行 `make grade` 完成全量评分。手动输入用于观察关键输出与路径格式，不代替官方评分。

## 4. 总体设计

| 任务 | 关键接口或数据 | 核心设计 | 验证方式 |
| --- | --- | --- | --- |
| `sleep` | `argc`、`atoi`、`sleep` | 参数校验后调用已有系统调用 | 3 项 sleep grader + shell |
| `pingpong` | `pipe`、`fork`、`wait` | 两条单向管道完成往返传递 | pingpong grader + shell |
| `primes` | `pipe`、递归、EOF | 每个筛选阶段对应一个进程 | primes grader + shell |
| `find` | `fstat`、`struct dirent`、`DIRSIZ` | 递归遍历目录树并比较文件名 | 2 项 find grader + shell |
| `xargs` | `read`、`fork`、`exec`、`MAXARG` | 每行拆词后作为一次 `exec` 的附加参数 | xargs grader + `xargstest.sh` |

五项程序都在 `UPROGS` 中注册。仅创建 `user/*.c` 不会让程序自动进入 xv6 的文件系统，QEMU 内的 shell 也就无法执行该命令。

```makefile
$U/_find\
$U/_pingpong\
$U/_primes\
$U/_sleep\
$U/_xargs\
```

## 5. sleep：用户态系统调用封装

### 5.1 题目要求

实现命令 `sleep ticks`，按用户输入的 tick 数暂停。tick 是 xv6 的时钟中断计数单位。内核已提供 `sys_sleep`，本任务只需编写 `user/sleep.c` 并将其注册为用户程序。

### 5.2 设计与关键实现

命令行参数以字符串形式传入。程序要求参数总数恰好为 2；缺参或多参时向标准错误输出用法并以非零状态退出。参数正确时使用 `atoi` 转换为整数，再调用用户态声明的 `sleep` 接口。

```c
if(argc != 2){
  fprintf(2, "Usage: sleep ticks\n");
  exit(1);
}
sleep(atoi(argv[1]));
exit(0);
```

### 5.3 操作与实际结果

```text
$ sleep
Usage: sleep ticks
$ sleep 10
$
```

官方 focused grader 中 `sleep, no arguments`、`sleep, returns` 和 `sleep, makes syscall` 均通过，说明程序既处理了缺少参数的情况，也确实进入了 `sleep` 系统调用路径。

### 5.4 分析与易错点

本任务的重点不是重写内核睡眠逻辑，而是正确地从用户态进入已有系统调用。若忽略 `argc` 检查就直接访问 `argv[1]`，缺少参数时会产生无效访问；若忘记 `exit`，程序也不符合 xv6 用户程序的约定。

## 6. pingpong：双向管道与父子进程同步

### 6.1 题目要求

父进程向子进程发送一个字节；子进程打印 `<pid>: received ping`，再把该字节回传；父进程读到回传数据后打印 `<pid>: received pong`。两个方向必须使用两条独立管道。

### 6.2 设计与关键实现

`p2c` 只负责父到子，`c2p` 只负责子到父。`fork` 后每个进程都会继承四个管道端，因此必须关闭本进程不使用的端点。子进程读 `p2c[0]` 后写 `c2p[1]`；父进程写 `p2c[1]` 后读 `c2p[0]`，最后用 `wait(0)` 回收子进程。

```c
if(pid == 0){
  close(p2c[1]);
  close(c2p[0]);
  read(p2c[0], &byte, 1);
  printf("%d: received ping\n", getpid());
  write(c2p[1], &byte, 1);
  exit(0);
}
```

### 6.3 操作与实际结果

一次实际运行如下。PID 由 xv6 运行时分配，数值并非固定测试条件。

```text
$ pingpong
4: received ping
3: received pong
$
```

`./grade-lab-util pingpong` 通过。

### 6.4 分析与易错点

管道的读端只有在所有写端关闭后才会收到 EOF。虽然本程序只交换一个字节，但关闭无用端仍是必要习惯：错误地保留写端会使更复杂的读循环一直等待。父进程的 `wait(0)` 保证子进程已经结束，避免留下僵尸进程。

## 7. primes：并发素数筛

### 7.1 题目要求

使用管道构造并发版素数筛：第一个进程把 2 到 35 写入管道；每一级取到的第一个数是当前素数，过滤其倍数后把剩余数字发送给下一级。所有输出完成后，初始进程才退出。

### 7.2 设计与关键实现

`sieve(left)` 先从左侧读出 `prime`；若读不到完整 `int`，说明上游已经关闭写端，本级关闭描述符并退出。否则创建右侧管道并 `fork`：父进程过滤数据，子进程递归成为下一级筛选器。父进程写完后关闭右侧写端，使子进程最终读到 EOF，再等待该子进程。

```c
while(read(left, &number, sizeof(number)) == sizeof(number)){
  if(number % prime != 0)
    write(right[1], &number, sizeof(number));
}
close(left);
close(right[1]);
wait(0);
```

### 7.3 操作与实际结果

```text
$ primes
prime 2
prime 3
prime 5
prime 7
prime 11
prime 13
prime 17
prime 19
prime 23
prime 29
prime 31
$
```

`./grade-lab-util primes` 通过，输出与 2 到 35 范围内的素数一致。

### 7.4 分析与易错点

这里的递归不是同一进程中的普通函数分解，而是由 `fork` 形成的进程管线。每一级都要关闭不再需要的读写端；如果下一级仍持有某个写端，它的 `read` 不会返回 0，管线无法自然结束。使用二进制 `int` 在管道中传值，避免了字符串格式化与重新解析。

## 8. find：递归目录遍历

### 8.1 题目要求

实现简化版 `find path name`，递归搜索给定目录树，输出文件名等于 `name` 的完整相对路径。

### 8.2 设计与关键实现

程序先用 `open` 和 `fstat` 获取路径类型。普通文件直接比较最后一个路径分量；目录则循环读取 `struct dirent`。xv6 的 `de.name` 为固定长度 `DIRSIZ` 字节，不能假设它已经以 NUL 结尾，因此复制后显式补 `0`。另外跳过 `.` 和 `..`，防止递归回到当前目录或父目录。

```c
memmove(p, de.name, DIRSIZ);
p[DIRSIZ] = 0;
if(strcmp(p, ".") == 0 || strcmp(p, "..") == 0)
  continue;
find(buf, target);
```

进入目录前还检查 `strlen(path) + 1 + DIRSIZ + 1` 是否超过 512 字节缓冲区，所有打开的文件描述符在返回前都会关闭。

### 8.3 操作与实际结果

```text
$ echo > b
$ mkdir a
$ echo > a/b
$ find . b
./b
./a/b
$
```

`./grade-lab-util find` 的 `find, in current directory` 与 `find, recursive` 两项均通过。

### 8.4 分析与易错点

字符串比较必须使用 `strcmp`，不能用 `==`；后者只比较两个指针地址。若不跳过 `.` 与 `..`，递归会形成循环。对固定长度目录项补 NUL 以及检查路径缓冲区上限，是避免名称比较错误和缓冲区越界的关键。

## 9. xargs：按行构造 exec 参数

### 9.1 题目要求

实现简化版 `xargs`：从标准输入逐行读取数据，保留命令行给出的原始命令与参数，并将本行以空格或制表符分隔的单词追加到后面；每读取一行就创建子进程执行一次命令。

### 9.2 设计与关键实现

主循环一次读取一个字符，遇到换行时终止当前字符串并调用 `run`。`run` 先把 `argv[1]` 到 `argv[argc - 1]` 放入参数数组，随后在输入缓冲区中原地把空格和制表符替换为字符串终止符，并保存每个单词的起始地址。参数数目受 `MAXARG` 限制，最终必须以空指针结束。

```c
args[n++] = p;
while(*p && *p != ' ' && *p != '\t')
  p++;
if(*p)
  *p++ = 0;
args[n] = 0;
```

子进程调用 `exec(args[0], args)`；父进程 `wait(0)` 后才读取下一行，因此一行输入对应一次已结束的子进程执行。

### 9.3 操作与实际结果

在干净文件系统中执行 xv6 自带脚本：

```text
$ sh < xargstest.sh
$ $ $ $ $ $ hello
hello
hello
$ $
```

输出的三行 `hello` 是脚本调用 `xargs` 的结果；额外的 `$` 是 xv6 shell 处理脚本输入时显示的提示符。`./grade-lab-util xargs` 通过。

### 9.4 分析与易错点

`exec` 只通过以空指针结尾的 `argv` 判断参数列表边界，因此遗漏 `args[n] = 0` 会导致不可预期的参数读取。本文实现的分词范围严格对应题目：空格和制表符分隔、每行执行一次；复杂引号语义和把多行打包成一次执行均不属于官方基础要求。

## 10. 综合验收

重新执行 `make grade` 后，官方评分脚本的实际结果如下。

| 测试项 | 结果 |
| --- | --- |
| sleep, no arguments | 通过 |
| sleep, returns | 通过 |
| sleep, makes syscall | 通过 |
| pingpong | 通过 |
| primes | 通过 |
| find, in current directory | 通过 |
| find, recursive | 通过 |
| xargs | 通过 |
| time | 通过 |

```text
Score: 100/100
```

这表明五项官方基础任务和时间记录均满足评分脚本要求。报告改写没有改变 xv6 源码；上述评分结果来自报告改写前后均重新执行的同一工作树。

## 11. 实验总结

Utilities 实验把抽象的 Unix 接口落实为可观察的用户程序。`sleep` 说明用户态如何进入已有系统调用；`pingpong` 和 `primes` 说明管道端关闭、EOF 与 `wait` 对进程管线的意义；`find` 体现了文件系统目录项的固定长度表示；`xargs` 则说明 `exec` 依赖一个以空指针结束的参数数组。完成这些程序后，我对 xv6 用户程序、进程和文件描述符的关系有了更具体的认识。

## 12. 提交检查清单

- [x] 五个用户程序均已登记到 `Makefile` 的 `UPROGS`。
- [x] 五个 focused grader 均通过。
- [x] `make grade` 的实际结果为 `Score: 100/100`。
- [x] `time.txt` 记录真实投入时间 8 小时。
- [x] 报告中的测试输出和截图均来自本机实际记录。
- [x] 本地 Git 已保存实现、报告设计和报告重构计划。
- [ ] 将本地分支合并并首次推送至 GitHub 远端。

## 13. 参考资料

1. MIT PDOS, [6.S081 2020 xv6 labs](https://pdos.csail.mit.edu/6.828/2020/xv6.html)。
2. 《xv6及Labs课程项目（2026）》课程项目说明，重点参考报告、仓库链接和现场演示要求。
3. [Iuriak/OS-Xv6-Lab-2023](https://github.com/Iuriak/OS-Xv6-Lab-2023)：仅参考实验报告的章节组织和验证呈现方式，正文、代码与图片均未复制。
4. [CNnx686/xv6-labs-2020](https://github.com/CNnx686/xv6-labs-2020)：本实验个人代码仓库。

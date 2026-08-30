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

### 3.1 可复现实验流程

为避免文件系统残留或遗漏构建步骤影响实验结果，本次实验遵循以下顺序：

1. 在 WSL 中进入 xv6 根目录，阅读同目录的 `README`、`user/echo.c` 和 `user/ls.c`，确认用户程序的头文件、参数传递方式与目录项读取方式；
2. 在 `user/` 新建相应 C 文件，并在 `Makefile` 的 `UPROGS` 变量中加入 `$U/_程序名\`；
3. 使用 `make qemu` 构建并启动系统，在 xv6 shell 中执行程序的题目示例；
4. 输入 `Ctrl-a x` 退出 QEMU，依次运行 `./grade-lab-util sleep`、`pingpong`、`primes`、`find` 与 `xargs`；
5. 最后运行 `make grade` 进行全量验收。对依赖干净文件系统的手动测试，先执行 `make clean` 再重新启动 QEMU；
6. 在 `time.txt` 中填入实际投入的整数小时数 `8`，并检查 `git status` 确认报告、源文件和时间文件均被 Git 跟踪。

上面的第 5 步与官方评分流程一致：`make grade` 会运行所有测试，而 `./grade-lab-util <名称>` 只运行名称匹配的 focused grader。这样既能在开发时快速定位问题，也能在提交前得到整体结论。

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

### 4.1 修改文件与职责

| 文件 | 本实验中的作用 |
| --- | --- |
| [`user/sleep.c`](../user/sleep.c) | 校验 tick 参数并调用现有 `sleep` 系统调用 |
| [`user/pingpong.c`](../user/pingpong.c) | 创建父子进程之间的两条单向管道 |
| [`user/primes.c`](../user/primes.c) | 递归创建并发素数筛进程管线 |
| [`user/find.c`](../user/find.c) | 递归读取目录项并输出同名路径 |
| [`user/xargs.c`](../user/xargs.c) | 将每行标准输入拆分为 `exec` 的附加参数 |
| [`Makefile`](../Makefile) | 在 `UPROGS` 中登记五个用户程序 |
| [`time.txt`](../time.txt) | 记录本实验实际投入时间 |

### 4.2 两类数据流

这五个任务可分为两类。`sleep` 是“用户态参数 → 系统调用 → 内核服务”的单向调用；`find` 与 `xargs` 主要处理字符串、目录项和参数数组。`pingpong` 与 `primes` 则体现了“管道字节流 + 多进程”的通信模型：

```text
pingpong:
父进程 -- p2c 写端 --> 子进程 -- c2p 写端 --> 父进程

primes:
2..35 -> [筛选进程：prime 2] -> [筛选进程：prime 3] -> ... -> EOF
```

所有使用管道的程序都遵循相同规则：不使用的端点立刻关闭；数据写完后关闭写端；读端据此得到 EOF；需要保留执行顺序时由父进程调用 `wait(0)`。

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

从调用链看，`user/sleep.c` 只负责用户态逻辑；`user/user.h` 提供可调用的函数声明；构建过程生成系统调用桩，随后由内核的系统调用分发逻辑进入 `kernel/sysproc.c` 中的 `sys_sleep`。这也是本任务不需要改动内核代码的原因：计时与阻塞逻辑已由内核实现，用户程序只负责准备参数并发起调用。

### 5.3 操作步骤

1. 创建 `user/sleep.c`，包含 `kernel/types.h` 和 `user/user.h`；
2. 参考现有用户程序的 `main(int argc, char *argv[])` 形式处理参数；
3. 在 `UPROGS` 中添加 `$U/_sleep\`，否则生成的 `fs.img` 中不会包含 `sleep`；
4. 通过 `make qemu` 启动 xv6，在 shell 中先验证缺参提示，再运行 `sleep 10`；
5. 退出 QEMU 后运行 focused grader 和最终 `make grade`。

### 5.4 操作与实际结果

```text
$ sleep
Usage: sleep ticks
$ sleep 10
$
```

官方 focused grader 中 `sleep, no arguments`、`sleep, returns` 和 `sleep, makes syscall` 均通过，说明程序既处理了缺少参数的情况，也确实进入了 `sleep` 系统调用路径。

### 5.5 分析与易错点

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

`fork` 前后的描述符分工如下。表中“关闭”不是可选的清理动作，而是管道生命周期的一部分。

| 进程 | `p2c[0]` | `p2c[1]` | `c2p[0]` | `c2p[1]` | 作用 |
| --- | --- | --- | --- | --- | --- |
| 父进程 | 关闭 | 写入 | 读取 | 关闭 | 发送后接收回传字节 |
| 子进程 | 读取 | 关闭 | 关闭 | 写入 | 接收后回传字节 |

### 6.3 操作步骤

1. 创建 `p2c` 与 `c2p` 两个管道，并检查 `pipe` 是否失败；
2. 调用 `fork` 后根据返回值区分父、子路径；
3. 父进程写一个字节到 `p2c[1]`，子进程从 `p2c[0]` 读取该字节并打印 ping；
4. 子进程把同一字节写到 `c2p[1]` 后退出；父进程从 `c2p[0]` 读取并打印 pong；
5. 父进程关闭剩余描述符并 `wait(0)`，最后退出。

### 6.4 操作与实际结果

一次实际运行如下。PID 由 xv6 运行时分配，数值并非固定测试条件。

```text
$ pingpong
4: received ping
3: received pong
$
```

`./grade-lab-util pingpong` 通过。

### 6.5 分析与易错点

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

从进程生命周期看，主进程负责把 2 到 35 送入第一个管道；第一级筛选进程先输出 2，并把不能被 2 整除的数传给下一层；第二级以 3 为首个数，继续过滤。最后一级在其左侧写端全部关闭后读到 EOF 并退出，退出信号通过每层的 `wait(0)` 逐层回收。因此，主进程只有在所有素数均打印、所有后代进程均退出后才结束。

### 7.3 操作步骤

1. 主进程创建初始管道并 `fork` 出第一个筛选阶段；
2. 主进程将 2 至 35 的每个 `int` 写入初始管道，写完后关闭写端；
3. 每个筛选阶段读取第一个完整 `int` 并打印 `prime <number>`；
4. 当前阶段创建新的右侧管道和子进程，只把不能被当前素数整除的整数写给下一阶段；
5. 读完左侧数据后关闭左读端和右写端，等待子进程，从而传递 EOF 与完成信号。

### 7.4 操作与实际结果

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

### 7.5 分析与易错点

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

路径构造采用“当前目录 + `/` + 目录项名称”的方式。例如搜索 `find . b` 时，根目录项 `b` 形成 `./b`；遇到目录 `a` 后递归进入 `./a`，其中的同名项形成 `./a/b`。`lastpart` 只取路径中最后一个 `/` 之后的部分进行名称比较，因此打印时仍保留完整相对路径。

### 8.3 操作步骤

1. 对传入路径调用 `open`；失败时报告无法打开该路径；
2. 调用 `fstat` 取得文件类型。非目录文件只比较其最后路径分量；
3. 对目录在缓冲区中追加 `/`，循环读取固定大小的 `struct dirent`；
4. 跳过空 inode、`.` 和 `..`；把 `de.name` 复制为以 NUL 结尾的 C 字符串；
5. 对每个合法子项递归调用 `find`，并在当前调用结束时关闭目录描述符。

### 8.4 操作与实际结果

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

### 8.5 分析与易错点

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

参数数组可抽象为以下形式。若执行 `echo hello too | xargs echo bye`，命令行提供的前缀是 `echo bye`，输入行提供的后缀是 `hello too`，最终执行的是 `echo bye hello too`：

```text
argv[1..]            : echo | bye
当前输入行拆分后      : hello | too
传给 exec 的 args    : echo | bye | hello | too | 0
```

### 9.3 操作步骤

1. 检查至少提供一个待执行命令；否则输出用法并退出；
2. 从标准输入逐字符读取到 `buf`，遇到换行时在末尾写入 `0`；
3. 将命令行中已有的参数复制到 `args` 前部，再跳过空格或制表符并记录每个输入单词的起始地址；
4. 检查参数数量不超过 `MAXARG - 1`，在末尾写入空指针；
5. `fork` 后由子进程 `exec`，父进程 `wait(0)`，然后处理下一行。

### 9.4 操作与实际结果

在干净文件系统中执行 xv6 自带脚本：

```text
$ sh < xargstest.sh
$ $ $ $ $ $ hello
hello
hello
$ $
```

输出的三行 `hello` 是脚本调用 `xargs` 的结果；额外的 `$` 是 xv6 shell 处理脚本输入时显示的提示符。`./grade-lab-util xargs` 通过。

### 9.5 分析与易错点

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

### 10.1 要求、证据与结论对应表

| 官方基础要求 | 报告中的实现证据 | 评分或运行证据 | 结论 |
| --- | --- | --- | --- |
| `sleep` 暂停指定 tick，缺参报错 | `user/sleep.c` 的参数校验与 `sleep(atoi(argv[1]))` | 3 项 sleep 测试通过 | 满足 |
| 双管道往返一个字节并打印 PID | `user/pingpong.c` 中的 `p2c`、`c2p`、`fork`、`wait` | pingpong 测试通过；有 shell 输出 | 满足 |
| 2 至 35 的管道并发素数筛 | `user/primes.c` 的 `sieve`、过滤、EOF 和递归子进程 | primes 测试通过；有完整素数输出 | 满足 |
| 在目录树中递归找同名文件 | `user/find.c` 的 `fstat`、目录项读取和递归 | 两项 find 测试通过；有 `./b`、`./a/b` 输出 | 满足 |
| 按行读取并为每行执行命令 | `user/xargs.c` 的逐字符读取、`exec` 参数构造与 `wait` | xargs 测试通过；有 `xargstest.sh` 输出 | 满足 |
| 记录实际投入时间 | `time.txt` | time 测试通过，文件内容为 `8` | 满足 |

评分脚本覆盖功能正确性，但本报告还保留了手动 shell 输出，原因是评分结果只能表明“通过”，而手动输出能够展示 PID 格式、路径格式、素数序列和脚本提示符等可观察行为。

```text
Score: 100/100
```

这表明五项官方基础任务和时间记录均满足评分脚本要求。报告改写没有改变 xv6 源码；上述评分结果来自报告改写前后均重新执行的同一工作树。

### 10.2 评分之外的提交准备

官方页面要求在提交前先通过 `make grade`，将源文件和 `time.txt` 纳入 Git，再进行提交操作。本课程项目以 GitHub 仓库和报告为主要交付线索，因此当前状态是：本地实现、测试记录、报告和时间文件均已提交到本地 Git；远端仓库已经创建，待本地分支合并并完成 GitHub 授权后进行首次推送。未在本报告中声称已经完成远端推送，以避免提交状态与事实不符。

## 11. 实验总结

Utilities 实验把抽象的 Unix 接口落实为可观察的用户程序。`sleep` 说明用户态如何进入已有系统调用；`pingpong` 和 `primes` 说明管道端关闭、EOF 与 `wait` 对进程管线的意义；`find` 体现了文件系统目录项的固定长度表示；`xargs` 则说明 `exec` 依赖一个以空指针结束的参数数组。完成这些程序后，我对 xv6 用户程序、进程和文件描述符的关系有了更具体的认识。

具体而言，本实验形成了以下可迁移的调试习惯：

1. 先从 `user/user.h` 和相邻示例程序确认用户态可用接口，不假设完整 Linux 标准库存在；
2. 对管道程序先画出每个进程保留和关闭的描述符，避免因引用计数未归零而无法得到 EOF；
3. 对递归目录程序同时检查递归终止条件、文件描述符关闭和路径缓冲区上界；
4. 对 `exec` 调用同时检查字符串存活期、参数数量上限和末尾空指针；
5. 先运行 focused grader 确认单项功能，再以 `make grade` 作为最终回归测试。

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

# xv6 Traps 实验报告

## 1. 实验信息与报告依据

| 项目 | 内容 |
| --- | --- |
| 课程与实验 | MIT 6.S081 2020，Lab: traps |
| 实验范围 | 官方基础任务：RISC-V 汇编分析、内核 backtrace、用户态定时 alarm |
| 姓名 | 陈南 |
| 运行环境 | Windows WSL2 + Ubuntu 24.04 |
| 模拟器 | QEMU 8.2.2（RISC-V virt） |
| 交叉编译器 | `riscv64-linux-gnu-gcc` 13.3.0 |
| xv6 基线 | 官方 `traps` 分支 |
| 代码分支 | `solution-traps` |
| 实际投入时间 | 10 小时（见根目录 `time.txt`） |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020> |

本报告依据 MIT 官方 Traps 实验说明、当前分支源码和本机实际执行的测试记录撰写。报告仅覆盖官方基础要求，不把“输出函数名和行号”等 optional challenge 计入完成内容。没有提供或实际保存的截图不会被虚构为实验截图。

## 2. 实验目标与提交要求

本实验围绕 xv6 中“用户态执行—陷入内核—处理—返回用户态”的控制流展开，目标是理解 RISC-V 的调用约定、栈帧、陷阱现场和用户级上行调用（upcall）。基础要求可分为三部分：

1. 阅读 `user/call.asm`，在 `answers-traps.txt` 回答 6 个有关参数寄存器、编译器内联、`jalr` 返回地址、字节序和变参函数的问题；
2. 实现 `backtrace()`，利用内核栈帧中的已保存返回地址与帧指针输出调用链；在 `sys_sleep` 与 `panic` 中调用它，并通过 `bttest`；
3. 新增 `sigalarm(interval, handler)` 与 `sigreturn()` 两个系统调用。进程每消耗指定数量的时钟 tick，内核转入用户处理函数；处理函数调用 `sigreturn()` 后，程序必须完整恢复到被中断的位置，并且处理函数执行期间不得重入。

提交时还需要保留官方源码历史、个人修改、`answers-traps.txt`、根目录 `time.txt` 和本报告。构建产物、`fs.img`、QEMU 输出和评分脚本不作为个人提交内容。

## 3. 实验准备与可复现流程

### 3.1 阅读的代码和资料

开始实现前阅读了官方实验网页与以下源码：

- `user/call.c` 和构建生成的 `user/call.asm`：RISC-V 调用约定及编译器优化结果；
- `kernel/trampoline.S`：用户寄存器保存到 trapframe、再从 trapframe 恢复的汇编路径；
- `kernel/trap.c`：`usertrap()` 对系统调用、设备中断和异常的分派；
- `kernel/riscv.h`：读取 RISC-V 控制/通用寄存器和页对齐宏；
- `kernel/printf.c`、`kernel/defs.h`：内核输出和函数声明；
- `kernel/proc.h`、`kernel/proc.c`：进程结构、分配与释放生命周期；
- `kernel/syscall.h`、`kernel/syscall.c`、`kernel/sysproc.c`：系统调用编号、分发表和内核实现；
- `user/user.h`、`user/usys.pl`、`user/alarmtest.c`：用户态接口、系统调用桩与官方测试程序。

### 3.2 实施顺序

1. 基于官方 `traps` 分支建立隔离工作分支，并先运行评分脚本确认初始状态；
2. 处理 Ubuntu 24.04/GCC 13 和 QEMU 的构建、启动兼容问题；
3. 先实现 Backtrace，运行 `./grade-lab-traps backtrace`；
4. 先运行 `./grade-lab-traps alarmtest` 得到“未加入 alarmtest”这一失败，再补全 Alarm 的完整闭环；
5. 运行 `./grade-lab-traps alarmtest`，确认 test0、test1、test2 全部通过；
6. `make fs.img` 生成当前汇编清单，据此写入 `answers-traps.txt`；
7. 运行评分脚本中的 `usertests`，确认修改未破坏其他 xv6 功能；
8. 最后填写真实耗时、运行全量 `make grade`、审查并提交。

这种分步方式把“调用链格式是否正确”“能否跳入 handler”“能否恢复现场”“能否防止重入”分开验证，避免一次改动过多而难以定位错误。

### 3.3 Ubuntu 24.04 / QEMU 兼容性处理

原始 `traps` 基线在 GCC 13 下会把教学 shell 中的递归结构诊断为 `-Winfinite-recursion`；又因 xv6 默认使用 `-Werror`，构建会在该警告处停止。`Makefile` 因此只追加 `-Wno-error=infinite-recursion`：仍保留全部其他警告为错误，不改变实验算法。

QEMU 启动前，`kernel/start.c` 配置了覆盖物理内存范围的 R/W/X NAPOT PMP 项，以使当前 QEMU 环境可以正常进入用户态。WSL 的 QEMU 8.2 在默认 TCG 配置下执行全量 `usertests` 会逼近评分脚本固定的 300 秒上限，因此 `QEMUOPTS` 增加 `-accel tcg,thread=multi`。该项只改变模拟器执行策略，不修改官方评分脚本、xv6 内核语义或测试程序。

若一次 QEMU 运行被超时强制终止，需先执行 `make clean` 再测试，避免可写的 `fs.img` 残留文件系统状态污染下一轮结果。

## 4. 相关原理

### 4.1 RISC-V 函数调用与栈帧

RISC-V ABI 用 `a0` 至 `a7`（`x10` 至 `x17`）传递前八个整数或指针参数，`ra` 保存返回地址，`s0` 在 xv6 的编译选项下同时被用作帧指针。一次普通函数调用可抽象为：

```text
调用者：准备 a0...a7 → jal/jalr（把下一条 PC 写入 ra）
被调者：建立栈帧，保存旧 s0 与必要的 ra → 执行函数体 → ret
```

启用 frame pointer 后，当前栈帧以 `s0` 为边界：`fp - 8` 保存该帧的返回地址，`fp - 16` 保存调用者的帧指针。不断读取这两个位置即可沿调用方向回溯。xv6 每个内核栈恰好一页，使用 `PGROUNDDOWN(fp)` 和 `PGROUNDUP(fp)` 限定循环范围可防止回溯越出本进程的内核栈页。

### 4.2 用户陷阱与 trapframe

用户态发生系统调用、时钟中断或异常时，硬件经 trampoline 进入 `usertrap()`。trampoline 会把通用寄存器保存到当前进程的 `p->trapframe`；`usertrapret()` 返回时再从该结构恢复寄存器，并以 trapframe 的 `epc` 作为返回用户态的程序计数器。

因此，alarm 的本质并不是在内核中直接调用用户 C 函数，而是在时钟中断处理结束前：

1. 保存被中断程序的完整 trapframe；
2. 将当前 trapframe 的 `epc` 改为用户 handler 地址；
3. 正常走 `usertrapret()`；
4. CPU 返回用户态后从 handler 执行；
5. handler 的 `sigreturn` 系统调用恢复保存的 trapframe，于是下一次返回用户态时重新从原 `epc`、原寄存器继续执行。

```text
被中断的用户程序
      │ timer interrupt
      ▼
usertrap: 保存 p->alarm_trapframe，epc ← handler
      │ usertrapret
      ▼
用户 handler ──sigreturn──► sys_sigreturn: 恢复完整 trapframe
      │                                      │
      └──────────────────────────────────────┘
                         返回原被中断指令
```

完整保存是关键：仅保存 `epc` 会使 a 寄存器、临时寄存器和被调用者保存寄存器等被 handler 覆盖，导致 test1 的计算继续执行时得到错误结果。

## 5. 任务一：RISC-V 汇编分析

### 5.1 `call.asm` 的实际观察

执行 `make fs.img` 后，`user/call.asm` 中 `main` 的关键指令如下：

```asm
24: 4635                 li a2,13
26: 45b1                 li a1,12
28: 00000517             auipc a0,0x0
2c: 7b850513             addi a0,a0,1976  # 格式串地址
30: 00000097             auipc ra,0x0
34: 5f6080e7             jalr 1526(ra)    # 626 <printf>
38: 4501                 li a0,0
```

`13` 位于 `a2`。`f(8)+1` 已在编译期折叠为常量 12，`main` 中没有对 `f` 的调用；`f` 中同样没有对 `g` 的调用，因为 `g(x)=x+3` 被内联。`printf` 位于 `0x626`，其 `jalr` 后 `ra` 为下一条指令地址 `0x38`。

### 5.2 字节序与变参调用的结论

对于 `unsigned int i = 0x00646c72`，小端内存字节顺序是 `72 6c 64 00`，即 ASCII 字符串 `rld`。`57616` 的十六进制形式是 `e110`，故输出为 `He110 World`。若机器为大端，为得到相同内存字节序，应令 `i=0x726c6400`；整数 57616 的数值输出不依赖内存字节序，不需要修改。

`printf("x=%d y=%d", 3)` 在 `y=` 后输出不确定的残留值，因为格式串要求第二个变参而调用者没有提供它；`printf` 仍会读取 ABI 约定的下一个参数位置。六项完整答案已写入 `answers-traps.txt`。

## 6. 任务二：内核 Backtrace

### 6.1 设计与实现

在 `kernel/riscv.h` 新增官方提示的 `r_fp()`，以内联汇编 `mv %0, s0` 读出当前帧指针。`kernel/defs.h` 声明 `backtrace(void)`，`kernel/printf.c` 中实现栈帧遍历：

```c
void
backtrace(void)
{
  uint64 fp = r_fp();
  uint64 bottom = PGROUNDDOWN(fp);
  uint64 top = PGROUNDUP(fp);

  printf("backtrace:\n");
  while(fp >= bottom && fp < top){
    printf("%p\n", *(uint64 *)(fp - 8));
    fp = *(uint64 *)(fp - 16);
  }
}
```

实现同时满足两个调用位置：

- 在 `sys_sleep()` 开始处调用，使官方 `bttest` 能触发并检查调用链；
- 在 `panic()` 输出 panic 文本后调用，使内核异常时也能得到同样的诊断信息。

每轮只在“当前帧指针仍位于其页对齐的内核栈页内”时读取返回地址和前一帧指针。这样终止条件来自内核栈的实际边界，而不是不可靠的空指针假设。

### 6.2 实际验证

实现前运行 focused grader 得到：

```text
backtrace test: FAIL ... got 0 expected 3
```

完成实现后实际运行：

```text
$ ./grade-lab-traps backtrace
== Test backtrace test ==
backtrace test: OK (6.1s)
```

评分器会读取三行以 `0x000000008...` 开头的地址，并用 `addr2line -e kernel/kernel` 验证其分别落在 `kernel/sysproc.c`、`kernel/syscall.c` 和 `kernel/trap.c`。该结果说明帧链起点、`fp-8` 返回地址偏移、`fp-16` 前帧偏移与页边界终止条件均正确。

## 7. 任务三：用户级 Alarm

### 7.1 系统调用接口与用户程序纳入镜像

首先将 `$U/_alarmtest` 加入 `Makefile` 的 `LAB=traps` 用户程序列表。随后在用户态声明并由 `usys.pl` 生成系统调用桩：

```c
int sigalarm(int, void (*)());
int sigreturn(void);
```

内核侧定义 `SYS_sigalarm=22`、`SYS_sigreturn=23`，在 `kernel/syscall.c` 的系统调用表登记 `sys_sigalarm`、`sys_sigreturn`。这保证了从 `alarmtest` 的 C 调用、用户态 `ecall`、内核编号分发直到 C 实现的路径完整连通。

### 7.2 进程状态设计

在 `struct proc` 中增加以下私有状态：

| 字段 | 含义 |
| --- | --- |
| `alarm_interval` | 用户请求的触发间隔，0 表示停用 |
| `alarm_ticks` | 距离上次触发累计的用户态时钟 tick |
| `alarm_handler` | 用户处理函数虚拟地址 |
| `alarm_active` | handler 是否尚未执行 `sigreturn` 的防重入标志 |
| `alarm_trapframe` | 被打断瞬间的完整用户寄存器现场 |

`allocproc()` 显式初始化前四项，`freeproc()` 也清零它们，防止已退出进程的 alarm 配置被下一个复用同一 `proc` 槽位的进程继承。`alarm_trapframe` 是嵌入的 `struct trapframe`，因而一次结构体赋值即可保存包括 `epc`、`ra`、`sp`、a 寄存器、s 寄存器与临时寄存器在内的完整现场。

### 7.3 `sigalarm` 与时钟中断处理

`sys_sigalarm()` 从参数寄存器取出 interval 和 handler，写入当前进程并将累计 tick 重置为 0。调用 `sigalarm(0, 0)` 后 `alarm_interval` 为 0，时钟中断路径不再产生新的 alarm；代码不以 handler 非零作为启用条件，因为官方提示 `periodic` 可能恰好位于用户虚拟地址 0。

在 `usertrap()` 中，仅在 `which_dev == 2`（时钟设备）且 `alarm_interval > 0` 且当前未处于 handler 时更新计数。达到间隔时：

```c
p->alarm_ticks = 0;
p->alarm_active = 1;
p->alarm_trapframe = *(p->trapframe);
p->trapframe->epc = p->alarm_handler;
```

计数在触发时重置，实现“周期性”而不是仅触发一次；`alarm_active` 在 handler 完成前保持为 1，因此即使 handler 自身消耗多个 tick 也不会嵌套跳入 handler。

### 7.4 `sigreturn` 的完整恢复

`sys_sigreturn()` 的主体是：

```c
uint64 a0 = p->alarm_trapframe.a0;
*(p->trapframe) = p->alarm_trapframe;
p->alarm_active = 0;
return a0;
```

先保存旧 `a0` 的原因是 `syscall()` 在系统调用返回时会把 C 函数返回值写入当前 `p->trapframe->a0`。若直接恢复 trapframe 后返回 0，会破坏被中断程序原有的 `a0`。返回保存的旧值可使这次写回与恢复后的 a0 一致。恢复的 `epc` 指向原来被时钟中断打断的指令，随后 `usertrapret()` 把整个现场送回用户态。

### 7.5 分阶段实际结果

在尚未把 `alarmtest` 放入文件系统前，刻意先执行评分脚本，得到以下预期失败：

```text
$ ./grade-lab-traps alarmtest
$ alarmtest
exec alarmtest failed
```

完成完整上行调用、恢复和防重入后，实际结果为：

```text
$ ./grade-lab-traps alarmtest
== Test running alarmtest ==
== Test   alarmtest: test0 ==
  alarmtest: test0: OK
== Test   alarmtest: test1 ==
  alarmtest: test1: OK
== Test   alarmtest: test2 ==
  alarmtest: test2: OK
```

其中 test0 验证 interval 到期后能进入 handler；test1 验证 `sigreturn` 后原程序和寄存器现场可继续运行；test2 验证处理函数未返回时 alarm 不会重入。

## 8. 测试记录与结果分析

| 验证项 | 实际命令/方式 | 实际结果 | 说明 |
| --- | --- | --- | --- |
| Backtrace 失败基线 | `./grade-lab-traps backtrace`（实现前） | `FAIL ... got 0 expected 3` | 证明初始系统未提供 backtrace 输出 |
| Backtrace | `./grade-lab-traps backtrace` | `OK (6.1s)` | 三个地址可解析到 `sysproc.c`、`syscall.c`、`trap.c` |
| Alarm | `./grade-lab-traps alarmtest` | test0、test1、test2 均 `OK` | 覆盖进入 handler、恢复与防重入 |
| 汇编问答 | `make grade` 中的 answers 项 | `answers-traps.txt: OK` | 文件存在且通过评分器格式检查；内容按生成的 `call.asm` 写成 |
| 全量回归 | `./grade-lab-traps usertests` | `usertests: OK (268.2s)` | 未破坏其他 xv6 用户态测试 |
| 最终完整评分 | `make grade` | `Score: 85/85`，`usertests: OK (207.0s)`，`time: OK` | 在填入 `time.txt=10` 后重新执行的官方评分闭环 |

`usertests` 的 268.2 秒低于脚本固定的 300 秒超时，因此本机配置满足官方时限。此结果也说明 alarm 的状态只作用于当前进程、只在用户时钟中断路径触发，并未造成通用系统调用或进程调度的回归。

根目录 `time.txt` 已按本人确认的实际投入时间填写单个整数 `10`。随后执行的最终 `make grade` 输出 `Score: 85/85`，所有功能项及 time 项均通过。两次 `usertests` 耗时不同属于 QEMU/WSL 运行时波动，二者都低于脚本固定的 300 秒时限。

## 9. 实验结论与反思

本实验完成了官方 Traps 基础要求：

1. 能从实际 RISC-V 汇编识别参数寄存器、`jalr` 的返回地址和编译器内联，并解释小端内存与变参函数的行为；
2. 能使用 `s0` 帧指针在单页内核栈中回溯调用链，并在正常调试路径和 panic 路径复用该能力；
3. 能把一次时钟中断转换为用户级 handler 调用，并通过保存/恢复完整 trapframe 使原程序无感继续执行；
4. 能使用明确的 `alarm_active` 状态解决 handler 重入问题；
5. 已由 `bttest`、`alarmtest` 三项和全量 `usertests` 的真实输出验证核心行为。

这次实验最重要的认识是：陷阱返回地址不是由普通 C 调用栈决定，而是由 trapframe 的 `epc` 和寄存器内容决定。修改 `epc` 可以把一次普通的用户态返回导向 handler；保存并恢复所有状态则可以让这次“改道”对原程序表现得像一次透明的中断。后续调试同类问题时，应优先确认“何时保存、保存了哪些寄存器、何时恢复、下一次返回所用的 `epc` 是什么”，而不是只检查 handler 是否被调用。

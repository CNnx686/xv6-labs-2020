# xv6 System calls 实验报告

## 1. 实验信息

| 项目 | 内容 |
| --- | --- |
| 课程实验 | MIT 6.S081 / 6.828 2020 xv6 Labs |
| 本次实验 | Lab: System calls |
| 实验分支 | solution-syscall（基于官方 syscall 分支） |
| 代码仓库 | https://github.com/CNnx686/xv6-labs-2020 |
| 实验者 | 陈南 |
| 实验耗时 | 2 小时 |
| 运行环境 | Windows + WSL2 Ubuntu 24.04、QEMU 8.2.2、riscv64-linux-gnu-gcc 13.3 |
| 最终评分 | 35/35 |

### 1.1 报告说明

本报告严格覆盖官方 System calls 实验的基础要求：实现 trace 与 sysinfo 两个系统调用，并通过官方评分脚本。没有实现“打印系统调用参数”或“计算系统负载”等 optional challenge，因此不把它们计入实验完成内容。

课程说明要求在报告中写明相关代码、适量的运行证据、项目仓库链接及结果分析，而不是单独提交源码。下文的代码片段和终端记录均来自本机实际实现与实际运行；没有虚构截图、PID、内存数值或评分数据。不同运行中的 PID 和测试耗时可能变化，属于正常现象。

## 2. 实验目的与任务

### 2.1 实验目的

1. 理解用户态程序通过 RISC-V 的 ecall 指令进入 xv6 内核的基本路径。
2. 掌握在 xv6 中新增系统调用时，用户态声明、系统调用号、汇编桩、内核分发表和内核处理函数之间的对应关系。
3. 理解进程控制块、fork 继承关系、内核空闲页链表以及用户/内核地址空间数据复制。
4. 通过官方自动化测试验证实现的正确性，而非仅凭能够编译或手工观察输出判断。

### 2.2 官方基础任务

| 功能 | 官方要求 | 本实验完成情况 |
| --- | --- | --- |
| trace | 根据位掩码跟踪指定系统调用；输出 PID、调用名、返回值；子进程继承掩码，其他进程不受影响 | 已完成 |
| sysinfo | 向用户空间返回空闲内存字节数与 state 不为 UNUSED 的进程数 | 已完成 |
| time.txt | 文件仅含本实验耗时整数 | 已完成，内容为 2 |
| 自动评分 | 通过 make grade | 已完成，35/35 |

## 3. 实验原理

### 3.1 xv6 系统调用路径

一个新的系统调用不能只写一个内核函数。用户程序、汇编桩和内核分发器必须使用同一个系统调用号，才能形成闭合的数据路径：

~~~text
用户程序（例如 trace / sysinfotest）
        │ 调用 C 原型
        ▼
user/user.h：函数声明
        │
        ▼
user/usys.pl：生成 user/usys.S 中的汇编桩
        │  将系统调用号写入 a7，执行 ecall
        ▼
kernel/syscall.c：读取当前进程 trapframe->a7
        │  由系统调用表查找处理函数
        ▼
kernel/sysproc.c：sys_trace() / sys_sysinfo()
        │
        ▼
返回值写回 a0，再返回用户态
~~~

其中，用户态调用的返回值经 trapframe 的 a0 寄存器带回。trace 正是利用这一点：先执行真正的系统调用，再读取已经写入 a0 的返回值并打印，因此输出反映的是“系统调用即将返回”时的结果。

### 3.2 系统调用号与用户态汇编桩

在 kernel/syscall.h 中为新增调用分配未占用的编号：

~~~c
#define SYS_trace  22
#define SYS_sysinfo 23
~~~

user/usys.pl 中每一项会在构建时生成相应的汇编桩；桩代码装载调用号并执行 ecall。因此新增：

~~~perl
entry("trace");
entry("sysinfo");
~~~

同时在 user/user.h 中预声明结构体并提供 C 原型。预声明避免用户头文件必须包含内核内部实现细节：

~~~c
struct sysinfo;
int trace(int);
int sysinfo(struct sysinfo *);
~~~

## 4. 实验环境、基线与可复现步骤

### 4.1 环境

实验在 WSL2 Ubuntu 24.04 中完成，xv6 在 QEMU RISC-V 虚拟机中运行。进入本实验目录后，基础操作为：

~~~sh
cd ~/xv6-labs-2020
git fetch
git switch -c solution-syscall origin/syscall
make grade
~~~

官方 syscall 基线尚未实现 trace 与 sysinfo 时，评分程序无法执行这两个用户程序；这正是本实验的起点。

### 4.2 本机工具链兼容处理

本机 GCC 13 会把 user/sh.c 中有意存在的递归命令解释器诊断为 infinite-recursion；项目默认把所有警告视为错误，导致基线无法构建。为保持其他警告仍为错误，只在 Makefile 中加入：

~~~make
CFLAGS = -Wall -Werror -Wno-error=infinite-recursion -O ...
~~~

此外，较新的 QEMU 会严格检查进入 S-mode 前的 PMP 权限。kernel/start.c 在 mret 前配置一个覆盖所有物理内存的 R/W/X NAPOT PMP 项。该处理只解决 QEMU 版本差异造成的启动问题，不改变 trace 或 sysinfo 的功能设计，也不属于本实验的额外功能。

## 5. 总体设计与修改文件

| 文件 | 修改目的 |
| --- | --- |
| Makefile | 把 trace 和 sysinfotest 加入 syscall 实验的文件系统镜像 |
| user/user.h | 声明 trace、sysinfo 及 struct sysinfo 前置声明 |
| user/usys.pl | 生成两个用户态系统调用汇编桩 |
| kernel/syscall.h | 分配 SYS_trace、SYS_sysinfo 编号 |
| kernel/syscall.c | 注册处理函数；建立调用名表；在返回前输出跟踪信息 |
| kernel/proc.h | 在 struct proc 中保存 tracemask |
| kernel/proc.c | fork 时继承掩码；提供 nproc() |
| kernel/sysproc.c | 实现 sys_trace() 与 sys_sysinfo() |
| kernel/kalloc.c | 提供 freemem() |
| kernel/defs.h | 声明 freemem() 和 nproc() |
| time.txt | 记录本实验实际耗时 2 小时 |

## 6. 功能一：trace 系统调用跟踪

### 6.1 题目要求与设计

trace(mask) 的 mask 是一个整数位图。若第 n 位为 1，则编号为 n 的系统调用应被打印。例如 read 的编号为 5，32 即 1 << 5，所以 trace 32 只跟踪 read。

为使跟踪信息属于“进程”而不是“全局开关”，在 struct proc 中增加 tracemask：

~~~c
int tracemask;  // System calls this process traces
~~~

这样某进程调用 trace 后，内核只修改当前进程的字段；其他进程的字段不变。fork 时将父进程掩码复制到新进程：

~~~c
np->tracemask = p->tracemask;
~~~

这恰好满足官方“随后 fork 的子进程继承、其他进程不受影响”的语义。

### 6.2 内核处理与分发

sys_trace() 使用 argint() 从用户传入的第一个参数读取整数，写入当前进程的 tracemask；参数不能读取时返回 -1：

~~~c
uint64
sys_trace(void)
{
  int mask;

  if(argint(0, &mask) < 0)
    return -1;
  myproc()->tracemask = mask;
  return 0;
}
~~~

kernel/syscall.c 中把 SYS_trace 映射到 sys_trace，并建立 syscall_names[]。在合法系统调用已经完成、返回值已经放入 a0 后判断位掩码：

~~~c
p->trapframe->a0 = syscalls[num]();
if(p->tracemask & (1 << num))
  printf("%d: syscall %s -> %d\n", p->pid, syscall_names[num],
         p->trapframe->a0);
~~~

将打印放在处理函数调用之后有两个原因：

1. 此时 a0 已是准确返回值，能够输出题目要求的返回结果。
2. trace 调用自身也可被跟踪：先将 mask 写入当前进程，再用新 mask 判断 SYS_trace 位。

### 6.3 实际运行记录

在 xv6 shell 中运行以下命令，实际输出为：

~~~text
$ trace 32 grep hello README
3: syscall read -> 1023
3: syscall read -> 966
3: syscall read -> 70
3: syscall read -> 0
~~~

32 对应 1 << SYS_read。四行输出说明 grep 连续读取 README，最后一次 read 返回 0，表示到达文件结尾；输出格式包含 PID、系统调用名和返回值，符合要求。

### 6.4 易错点与分析

| 易错点 | 后果 | 本实现的处理 |
| --- | --- | --- |
| 只增加 sys_trace()，未增加用户态桩 | 用户程序无法链接或无法进入内核 | 同步修改 user.h、usys.pl、syscall.h、syscall.c |
| 在 fork 前后遗漏掩码复制 | 子进程的系统调用不被追踪 | 在 fork 为子进程设置返回值后复制 tracemask |
| 打印发生在调用处理函数之前 | 无法得到实际返回值 | 在 a0 写入返回值后打印 |
| 使用全局 mask | 会意外影响无关进程 | mask 保存于每个 struct proc |
| 不维护系统调用名称表 | 只能打印编号，不能满足输出格式 | 建立 syscall_names[] 并与系统调用号对应 |

## 7. 功能二：sysinfo 系统信息查询

### 7.1 题目要求与数据结构

sysinfo 的唯一参数是用户空间中 struct sysinfo 的地址。结构体由题目给定：

~~~c
struct sysinfo {
  uint64 freemem;  // amount of free memory (bytes)
  uint64 nproc;    // number of process
};
~~~

其中 freemem 是空闲物理内存的字节数，nproc 是进程状态不为 UNUSED 的进程数。内核不能直接解引用用户传入的指针，必须通过 copyout() 把内核中的结果复制到当前进程的用户页表。

### 7.2 空闲内存统计

xv6 的可分配物理页由 kmem.freelist 单链表管理，每个节点对应一页。freemem() 获取 kmem.lock 后遍历链表，计数后解锁，最后乘以 PGSIZE：

~~~c
uint64
freemem(void)
{
  struct run *r;
  uint64 n = 0;

  acquire(&kmem.lock);
  for(r = kmem.freelist; r; r = r->next)
    n++;
  release(&kmem.lock);
  return n * PGSIZE;
}
~~~

加锁保证遍历期间 kalloc() 或 kfree() 不会并发修改空闲链表，返回值反映一次一致的观察结果。

### 7.3 进程数统计

进程表是固定长度数组 proc。每个进程槽都有独立锁；nproc() 逐项获取锁，判断 state 是否为 UNUSED，计数后立即释放锁：

~~~c
uint64
nproc(void)
{
  struct proc *p;
  uint64 n = 0;

  for(p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if(p->state != UNUSED)
      n++;
    release(&p->lock);
  }
  return n;
}
~~~

这里统计的是“已占用的进程槽”，所以 RUNNING、RUNNABLE、SLEEPING、ZOMBIE 等状态均要计入；只有 UNUSED 不计入。这与官方定义完全一致。

### 7.4 sys_sysinfo() 与用户空间复制

内核处理函数首先通过 argaddr() 获取用户地址，在内核栈上填充结构体，再用 copyout() 复制给当前进程：

~~~c
uint64
sys_sysinfo(void)
{
  struct sysinfo info;
  uint64 addr;

  if(argaddr(0, &addr) < 0)
    return -1;
  info.freemem = freemem();
  info.nproc = nproc();
  if(copyout(myproc()->pagetable, addr, (char *)&info, sizeof(info)) < 0)
    return -1;
  return 0;
}
~~~

如果用户地址无效，copyout() 返回负值，系统调用返回 -1，而不是让内核直接访问非法用户地址。这是用户态/内核态隔离在该实验中的具体体现。

### 7.5 实际运行记录

~~~text
$ sysinfotest
sysinfotest: start
sysinfotest: OK
~~~

sysinfotest: OK 是官方给出的通过判据。该测试会检查内存统计、进程统计以及非法用户地址等情形，表明返回结构体已被正确复制到用户空间。

## 8. 验证过程与结果分析

### 8.1 增量验证方法

实现前先运行对应评分项，确认基线尚缺少 trace 与 sysinfo；每完成一个功能后执行针对性测试，最后运行完整评分。这样能够把问题限制在最近修改的功能中，避免在所有代码完成后才集中排查。

### 8.2 官方评分记录

最终以官方评分脚本执行完整测试集。下表是一次实际运行的输出结果；秒数为该次环境下的观测值，不作为功能正确性的判据。

| 测试项 | 实际结果 | 说明 |
| --- | --- | --- |
| trace 32 grep | OK（7.1s） | 能按 read 的位掩码输出追踪记录 |
| trace all grep | OK（1.5s） | 低 31 位全开时可追踪全部相应调用 |
| trace nothing | OK（1.3s） | 未指定的进程不会被误追踪 |
| trace children | OK（18.9s） | 子进程正确继承 tracemask |
| sysinfotest | OK（3.7s） | 空闲内存、进程计数和 copyout 均正确 |
| time | OK | time.txt 是单个合法整数 |
| 总分 | Score: 35/35 | 通过本实验全部基础自动测试 |

关键终端末尾输出如下：

~~~text
trace children: OK (18.9s)
== Test sysinfotest ==
$ make qemu-gdb
sysinfotest: OK (3.7s)
== Test time ==
time: OK
Score: 35/35
~~~

### 8.3 对需求的对应结论

1. trace 的调用号、用户态桩、内核分发、参数保存和输出逻辑均已接通。
2. tracemask 保存于进程控制块并在 fork 时复制，因此既实现继承，也避免影响无关进程。
3. sysinfo 在持锁状态下读取空闲页链表和进程槽状态，并通过 copyout() 返回用户空间。
4. 自动评分同时覆盖了 trace 的掩码、无追踪、子进程继承和 sysinfo 的核心行为，最终 35/35 为全部基础要求的直接证据。

## 9. 提交检查清单

- [x] 仅完成官方基础要求，未把 optional challenge 伪装为必做内容。
- [x] trace 与 sysinfotest 已加入 UPROGS，能进入 xv6 文件系统镜像。
- [x] 新系统调用在用户态声明、汇编桩、编号、内核分发表和处理函数中保持一致。
- [x] trace 输出在系统调用返回后执行，输出 PID、名称和返回值。
- [x] tracemask 可随 fork 继承，且不影响其他进程。
- [x] sysinfo 使用 copyout() 返回数据，并对共享内核数据结构加锁读取。
- [x] time.txt 内容为实际耗时 2。
- [x] 完整官方评分为 35/35。
- [ ] 按课程后续安排将本分支推送/合并到远程仓库；该动作需先确定远程多实验分支布局。

## 10. 实验总结

本实验的关键收获是理解“新增系统调用”是跨越用户态和内核态的一条完整链路，而不是单独增加一个 C 函数。trace 展示了进程私有状态如何在 fork 中继承，也展示了系统调用分发器如何在统一位置观察返回值；sysinfo 则体现了内核中读取共享状态时的加锁，以及向用户地址返回数据时必须使用 copyout() 的安全边界。

通过先运行基线、再按功能执行定向测试、最后执行完整评分的方式，能够在较小范围内定位问题。最终结果为 35/35，满足 System calls 实验的全部官方基础要求。

## 11. 参考资料

1. MIT PDOS, Lab: System calls (2020): https://pdos.csail.mit.edu/6.828/2020/labs/syscall.html
2. MIT PDOS, xv6 book 第 2 章及第 4 章 4.3、4.4 节（官方实验页指定的预习内容）。
3. xv6-riscv syscall 分支源码及本实验提交：本报告第 1 节的项目仓库链接。

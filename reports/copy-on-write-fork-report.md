# xv6 Copy-on-Write Fork（COW）实验报告

## 1. 实验信息与报告依据

| 项目 | 内容 |
| --- | --- |
| 课程与实验 | MIT 6.S081 2020，Lab: Copy-on-Write Fork for xv6 |
| 实验范围 | 官方 COW Fork 基础任务，不包含“Lazy allocation 与 COW 同时兼容”和性能测量两个 optional challenge |
| 姓名 | 陈南 |
| 运行环境 | Windows WSL2 + Ubuntu 24.04 |
| 模拟器 | QEMU 8.2.2，RISC-V virt 机器模型 |
| 交叉编译器 | `riscv64-linux-gnu-gcc` 13.3.0 |
| xv6 起始基线 | 官方 `cow` 分支 |
| 实现分支 | `solution-cow` |
| 实际投入时间 | 12 小时（根目录 `time.txt` 仅含整数 `12`） |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020> |

报告以 MIT 官方 COW 实验说明、官方 `grade-lab-cow`、本次工作区源码和本机真实测试输出为依据。报告的章节层级、实验叙述粒度参考了已有 xv6 实验报告的组织方式，但所有实现说明、代码片段和测试记录均针对本次实验重新撰写；未保存运行截图，因此不虚构图片或截图结论。

## 2. 实验目标与官方要求

原始 xv6 的 `fork()` 由 `uvmcopy()` 为子进程逐页 `kalloc()` 并复制父进程的用户内存。若子进程马上 `exec()`，这些复制页会立刻被替换，时间和内存都被浪费。COW 的核心是把复制时机从 `fork()` 推迟到某一方第一次写共享页时。

本实验完成的官方基础要求如下：

1. 修改 `uvmcopy()`：子页表直接指向父进程原有物理页，而不分配并复制整页；对于原本可写的用户页，清除父子两个 PTE 的 `PTE_W`；
2. 在 `usertrap()` 识别写页故障。当故障 PTE 为 COW 页时，分配新物理页、复制旧页、将故障进程的 PTE 改为指向新页并恢复写权限；
3. 为可被多个页表引用的物理页维护引用计数，只有最后一个 PTE 引用消失时才放回空闲链表；
4. 修改 `copyout()`：内核向 COW 用户页写入数据时同样先解除共享，不能绕过用户态页故障路径；
5. 通过 `cowtest`、`usertests` 与 `make grade`，并提交只含实际小时数的 `time.txt`。

## 3. 原理与总体设计

### 3.1 从立即复制到写时复制

普通 `fork()` 的内存处理可以概括为：

```text
父虚拟页 ──► 父物理页
                 │  fork 时立即 kalloc + memmove
子虚拟页 ──► 子物理页
```

本实验将其改为先共享、后复制：

```text
fork 后
父虚拟页 ──┐
           ├──► 同一物理页（refcount = 2）
子虚拟页 ──┘
两份可写 PTE 均改为：PTE_W = 0，PTE_COW = 1

任一方首次写入
store page fault (scause = 15)
          │
          ▼
分配新页 → 复制原页 → 故障方改映射为新页、PTE_W = 1、PTE_COW = 0
```

读访问仍可直接使用共享页；只有真实发生写入才消耗新的 4096 字节物理页。这正是 COW 在“`fork` 后紧接着 `exec`”场景节省内存的原因。

### 3.2 PTE 状态表示

RISC-V Sv39 页表中有两个 RSW（Reserved for Software）位，硬件不会解释它们。本实现定义：

```c
#define PTE_COW (1L << 8)
```

位 8 位于 `PTE_FLAGS()` 返回的低 10 位中，更新叶 PTE 时会被自然保留。使用独立标志的必要性在于：仅凭 `PTE_W == 0` 无法区分“共享的 COW 数据页”和“本来就不应写入的只读代码页”。本实现只给原先带 `PTE_W` 的页添加 `PTE_COW`；原生只读页仍保持只读，写入时不会被错误地变成可写页。

### 3.3 页状态与引用计数

物理页的所有权变化如下表所示。

| 时机 | PTE 关系 | 引用计数变化 | 物理页动作 |
| --- | --- | --- | --- |
| `kalloc()` 获得空闲页 | 一个新拥有者 | 设为 1 | 从空闲链表移除 |
| `uvmcopy()` 共享用户页 | 父、子 PTE 指向同一页 | `+1` | 不复制 |
| COW 写故障且计数大于 1 | 故障方换到新页 | 新页为 1，旧页 `-1` | 复制 4096 字节 |
| COW 写故障且计数等于 1 | 仅剩一个 PTE | 不变 | 仅恢复 `PTE_W`，不复制 |
| `uvmunmap()` / 进程退出 | 一个 PTE 消失 | `-1` | 计数为 0 才重新进入空闲链表 |

引用计数数组大小为 `(PHYSTOP - KERNBASE) / PGSIZE`，下标由 `(pa - KERNBASE) / PGSIZE` 计算。因此数组只覆盖 xv6 实际可分配的 RAM 区间，而不会为低地址设备空间浪费条目。计数和空闲链表由现有 `kmem.lock` 同时保护：这样 `kfree()` 判断“是否最后一个引用”和把页面链入 freelist 是同一临界区中的动作。

### 3.4 统一的 COW 拆分入口

用户态写入和内核 `copyout()` 都可能修改用户页。若分别实现两套复制逻辑，权限标志、引用计数和错误处理很容易不一致。因此在 `kernel/vm.c` 中实现公共函数：

```c
int cowbreak(pagetable_t pagetable, uint64 va);
```

该函数先以 `PGROUNDDOWN()` 得到页首地址，验证 PTE 同时具有 `PTE_V`、`PTE_U` 和 `PTE_COW`，然后采用以下两条路径：

```text
refcount == 1 ─► 修改原 PTE：保留同一 PA，置 PTE_W，清 PTE_COW
refcount > 1  ─► kalloc 新页 → memmove 原页 → 更新 PTE → kfree 原页（计数减一）
```

两条路径都在修改 PTE 后执行 `sfence_vma()`，使当前硬件地址转换缓存不继续使用旧的无写权限映射。若 `kalloc()` 失败或 PTE 不是有效 COW 用户页，函数返回 `-1`，由调用方按原有错误路径处理。

## 4. 关键实现说明

### 4.1 `kernel/kalloc.c`：引用计数与释放时机

`kinit()` 先把所有可管理页的计数置为 1，再调用原有 `freerange()`。初始化阶段的每次 `kfree()` 会把计数减到 0 并放入空闲链表；随后 `kalloc()` 取出页面时重新设为 1。这样初始空闲页和运行期释放页使用同一套规则。

```c
acquire(&kmem.lock);
if(--refcount[pa2index((uint64)pa)] > 0){
  release(&kmem.lock);
  return;
}
// 只有计数为 0 的页面才写入 freelist。
memset(pa, 1, PGSIZE);
r = (struct run*)pa;
r->next = kmem.freelist;
kmem.freelist = r;
release(&kmem.lock);
```

`krefinc()` 与 `krefcount()` 也使用 `kmem.lock`。前者只在 `uvmcopy()` 成功建立共享关系前增加计数；若子页表映射失败，立即 `kfree(pa)` 回滚该次增加，避免泄漏。

### 4.2 `kernel/vm.c`：共享映射和拆分

`uvmcopy()` 不再调用 `kalloc()` 或 `memmove()`。它读取父 PTE 的物理地址和 flag；若原页可写，就把父 PTE 和将要映射到子页表的 flag 都改成“只读 + COW”，递增该物理页的引用计数后映射到子页表。循环完成后刷新当前 hart 的 TLB，避免父进程继续沿用 fork 前缓存的可写翻译。

```c
if(flags & PTE_W){
  flags = (flags & ~PTE_W) | PTE_COW;
  *pte = PA2PTE(pa) | flags;
}
krefinc(pa);
if(mappages(new, i, PGSIZE, pa, flags) != 0){
  kfree((void*)pa);
  goto err;
}
```

对于已是 COW 的父页（例如连续多次 `fork`），其 `PTE_W` 已被清除但 `PTE_COW` 会保留，新的子进程继续共享该页并递增引用计数。对于原生只读页，既不添加 COW 标志，也不会因为写故障而被提升权限。

### 4.3 `kernel/trap.c`：用户态 store page fault

RISC-V 的 `scause == 15` 表示 store/AMO page fault。该分支放在系统调用与设备中断分支之后、通用 unexpected trap 之前：

```c
} else if(r_scause() == 15){
  if(cowbreak(p->pagetable, r_stval()) != 0)
    p->killed = 1;
}
```

只有 `cowbreak()` 验证成功才返回用户态重试原 store 指令；非法写、向只读代码写入或内存耗尽都会使当前进程沿 xv6 既有 `p->killed` / `exit(-1)` 路径结束，不会让内核继续带着错误状态运行。

### 4.4 `copyout()`：内核写入同样解除共享

`copyout()` 用于把内核缓冲区写入给定的用户页表，例如 `read()` 把文件内容写进用户缓冲区。内核绕开用户 CPU 的 store 指令，因此不会产生用户态 page fault；若仍直接取得物理地址写入，就会把数据错误地泄露给共享该页的另一个进程。

实现先检查页地址小于 `MAXVA`，保持原 `walkaddr()` 对非法地址返回 `-1` 的语义；随后如发现 COW 标志则调用 `cowbreak()`，最后才执行原有的 `walkaddr()` 和 `memmove()`。这一边界检查也避免了对恶意超大地址直接调用 `walk()` 而触发内核 panic。

```c
va0 = PGROUNDDOWN(dstva);
if(va0 >= MAXVA)
  return -1;
pte_t *pte = walk(pagetable, va0, 0);
if(pte != 0 && (*pte & PTE_COW) && cowbreak(pagetable, va0) != 0)
  return -1;
pa0 = walkaddr(pagetable, va0);
```

## 5. 实施过程与问题定位

### 5.1 基线与 Red 阶段

在官方 `cow` 基线并完成本机编译兼容配置后，先运行：

```text
$ make LAB=cow GRADEFLAGS="simple" grade
== Test running cowtest ==
== Test   simple ==
  simple: FAIL
    Number of appearances of 'simple: ok'
    got: 0
    expected: 2
```

这是预期失败：`cowtest` 的 `simple` 故意先分配超过可用物理内存一半的空间；原始逐页复制的 `fork()` 无法再为子进程分配整套页面，因此不能输出两次 `simple: ok`。该失败证明评分项能够检测到“仍在立即复制”的错误实现。

完成共享映射、写故障与引用计数后，重跑同一评分项得到 `simple: OK`。随后执行完整 COW 专项，`simple`、`three`、`file` 三项均通过。

### 5.2 `copyout` 回归缺陷与修复

第一次全量 `usertests` 中，前两个项目通过，第三项出现：

```text
test execout: OK
test copyin: OK
test copyout: panic: walk
```

回溯新增路径可知：`usertests copyout` 会验证内核对越界用户地址的防御。原 `copyout()` 首先调用 `walkaddr()`，后者在 `va >= MAXVA` 时返回 0；新增 COW 检查却在此之前直接调用 `walk()`，而 `walk()` 对超出 `MAXVA` 的地址按设计 `panic`。因此问题是新增路径破坏了原有错误返回语义，而不是引用计数或 COW 复制本身出错。

修复为在调用 `walk()` 前加 `if(va0 >= MAXVA) return -1;`。修复后先进行最小复测：

```text
$ usertests copyout
usertests starting
test copyout: OK
```

再执行官方全量 `usertests`，确认该边界修复没有引入其他回归。

### 5.3 WSL/QEMU 环境兼容

Ubuntu 24.04 的 GCC 13 会将 xv6 shell 的预期递归命令遍历诊断为 `-Winfinite-recursion`，而原 Makefile 把所有 warning 视为 error。为保持其余告警仍严格处理，仅增加 `-Wno-error=infinite-recursion`。

当前 QEMU 8.2 在本机运行 xv6 前需要允许 S-mode 访问物理内存，因此在 `kernel/start.c` 的 `mret` 前设置覆盖物理内存的 R/W/X NAPOT PMP 项；并在 QEMU 参数加入 `-accel tcg,thread=multi`。这些改动仅用于当前 WSL/QEMU 的启动与性能兼容，不改变 COW 的页表、复制、引用计数或评分规则。

## 6. 测试记录与结果分析

### 6.1 专项与回归测试

本次实际完成的验证如下。

| 验证阶段 | 命令或操作 | 真实结果 | 覆盖意义 |
| --- | --- | --- | --- |
| Red 基线 | `make LAB=cow GRADEFLAGS="simple" grade` | `simple` 失败，`simple: ok` 出现次数为 0 | 证明原逐页复制无法通过内存压力测试 |
| COW Green | 同一 `simple` 评分项 | `simple: OK` | 验证共享映射、首次写时复制和引用计数基础闭环 |
| COW 专项 | `cowtest` / 官方 COW 评分 | `simple`、`three`、`file` 均为 OK | 覆盖父子共享、多进程写入和文件相关路径 |
| 缺陷复测 | `usertests copyout` | `test copyout: OK` | 验证非法地址不会触发 `walk` panic，且内核写 COW 页能正确拆分 |
| 全量回归 | `./grade-lab-cow usertests` | 195.0 秒，`copyin`、`copyout`、all tests 均为 OK | 覆盖通用系统调用、进程、文件系统和 COW 兼容性 |
| 最终评分 | `make LAB=cow grade` | 见 6.2 | 在同一官方评分流程中复核所有分项和工时 |

195.0 秒低于官方 `usertests` 的 300 秒时限。`copyin` 和 `copyout` 都通过尤其重要：前者说明共享页在内核读取时没有被错误破坏，后者证明内核写路径也遵守 COW 语义，而不是只依赖用户态陷阱处理。

### 6.2 最终评分

本次实际执行：

```text
$ make LAB=cow grade
== Test   simple ==
  simple: OK
== Test   three ==
  three: OK
== Test   file ==
  file: OK
== Test   usertests: copyin ==
  usertests: copyin: OK
== Test   usertests: copyout ==
  usertests: copyout: OK
== Test   usertests: all tests ==
  usertests: all tests: OK
== Test time ==
time: OK
Score: 110/110
```

该实验的官方满分实际为 110 分：COW 专项 80 分、`usertests` 29 分、`time.txt` 1 分。本机最终评分为 **110/110**；全量 `usertests` 在这一轮耗时 197.7 秒，低于脚本设定的 300 秒时限。

## 7. 实验结论与反思

本实验完成了 COW Fork 的基础闭环：`fork()` 后父子进程共享物理页；可写页被临时降为只读并标记为 COW；第一次写入才分配私有副本；所有共享映射最终由引用计数安全释放；内核 `copyout()` 也走同一拆分规则。

实现中最关键的边界是“只读”不等于“COW”。只清除 `PTE_W` 会使代码段等原生只读映射与共享数据页混淆，因此必须用 RSW 软件保留位显式记录 COW 状态。另一个关键点是物理页生命周期不再与单个页表一一对应：`uvmunmap()` 仍会逐个调用 `kfree()`，但 `kfree()` 的语义从“必然归还页面”转变为“释放一次引用，最后一次才归还页面”。

本实验未实现 Lazy allocation 与 COW 的联合版本，也未统计页复制字节数或分配次数；二者均是官方 optional challenge，不计入本次基础要求。后续若扩展两种机制，需要进一步定义“缺失 PTE”和“存在但只读的 COW PTE”在 `usertrap()` 中的优先级，并确保它们共享的 `copyout()` 路径不会互相覆盖。

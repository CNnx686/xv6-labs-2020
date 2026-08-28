# xv6 Lazy page allocation 实验报告

## 1. 实验信息与报告依据

| 项目 | 内容 |
| --- | --- |
| 课程与实验 | MIT 6.S081 2020，Lab: xv6 lazy page allocation |
| 实验范围 | 官方基础任务：延迟 `sbrk`、用户页故障分配、稀疏页的释放/复制/系统调用复制 |
| 姓名 | 陈南 |
| 运行环境 | Windows WSL2 + Ubuntu 24.04 |
| 模拟器 | QEMU 8.2.2（RISC-V virt） |
| 交叉编译器 | `riscv64-linux-gnu-gcc` 13.3.0 |
| xv6 基线 | 官方 `lazy` 分支 |
| 实现分支 | `solution-lazy` |
| 实际投入时间 | 10 小时（Lazy 实验提交时的 `time.txt` 记录） |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020> |

本报告依据 MIT 官方 Lazy page allocation 实验说明、当前实现源码与本机真实测试输出撰写。仅完成官方基础要求；不把“使 Lazy 兼容 Page tables 实验中替换后的 `copyin_new`”这一 optional challenge 计入实验成果。未实际保存截图，因此不虚构截图或图片说明。

## 2. 实验目标与提交要求

传统 xv6 中，用户程序调用 `sbrk(n)` 时，内核立即为新增范围内的每个页面分配物理内存并建立页表映射。对于大而稀疏的地址空间，这会产生大量尚未真正使用的分配工作。本实验将该策略改为延迟分配：`sbrk` 只扩大进程可用地址范围；页面第一次被读取、写入或作为系统调用缓冲区使用时，内核才分配一页物理内存并映射它。

官方基础要求如下：

1. 删除 `sys_sbrk()` 增长内存时的立即分配，改为只更新 `p->sz`；
2. 在 `usertrap()` 处理来自用户态的 load/store page fault（`scause` 为 13 或 15），为合法缺页分配、清零和映射物理页；
3. 正确处理负数 `sbrk`、越过 `sbrk` 范围的访问、用户栈下方保护页、物理内存耗尽、`fork` 对稀疏页表的复制，以及尚未映射地址传给 `read/write` 等系统调用的情况；
4. 通过 `lazytests`、`usertests` 和最后的 `make grade`；根目录 `time.txt` 只写一个真实投入小时整数。

## 3. 代码阅读、基线与实施流程

### 3.1 阅读范围

编码前阅读了官方说明及以下源文件：

- `kernel/sysproc.c`：`sys_sbrk()` 的原始 `growproc(n)` 调用；
- `kernel/trap.c`：用户态系统调用、设备中断和异常在 `usertrap()` 中的分支顺序；
- `kernel/vm.c`：`walkaddr`、`mappages`、`uvmunmap`、`uvmdealloc`、`uvmcopy`、`copyin/copyout/copyinstr`；
- `kernel/proc.h`：`p->sz`、`p->pagetable` 和 trapframe 中的用户栈指针；
- `grade-lab-lazy`：评分重点和完整 `usertests` 覆盖的场景；
- `user/lazytests.c`：按需分配、缩小/释放和内存耗尽的专用测试。

### 3.2 TDD 式实施顺序

1. 在官方 `lazy` 基线上建立隔离分支；
2. 先运行原始 `make grade`，记录 GCC 13 下构建失败；只加入已在前序实验验证过的最小环境兼容修改；
3. 运行 `lazy: map` 与 `lazy: unmap`，记录功能 Red：两个项目均失败；
4. 实现统一 `lazyalloc()`，再改动 `sbrk`、陷阱路径、页表释放/复制和复制入/出路径；
5. 重跑两个专用评分项，得到 Green；
6. 运行 `./grade-lab-lazy usertests` 验证完整回归；
7. 填入本人确认的实际时间后运行最终 `make grade`，审查、合并并推送。

这种顺序使“构建环境问题”“按需映射能力”“稀疏页生命周期”“系统调用缓冲区”分开观察，避免把多个故障混在一次调试中。

### 3.3 Ubuntu 24.04 / QEMU 兼容性

原始基线的 `user/sh.c` 会被 GCC 13 诊断为 `-Winfinite-recursion`，而 xv6 默认启用 `-Werror`，从而在编译 shell 时停止。本实现仅在 `Makefile` 中增加 `-Wno-error=infinite-recursion`，保留其余警告仍为错误。

为适配当前 QEMU，在 `kernel/start.c` 的 `mret` 前配置覆盖可用物理内存的 R/W/X NAPOT PMP 项。WSL 中 QEMU 8.2 的默认 TCG 执行可能使官方 300 秒 `usertests` 时限过紧，因此在 `QEMUOPTS` 增加 `-accel tcg,thread=multi`。这三项均为环境兼容措施，不改变 Lazy 算法、官方评分脚本或用户程序语义。

## 4. 实验原理

### 4.1 从 `sbrk` 到页故障

`p->sz` 表示进程拥有的用户虚拟地址范围上界，不等价于“其中每一个虚拟页都已经有物理页”。延迟分配后，调用 `sbrk(PGSIZE)` 只执行：

```text
旧 p->sz ── sbrk(PGSIZE) ──► 新 p->sz
             不调用 kalloc，不建立叶 PTE
```

若用户程序后来访问这个范围，MMU 查不到有效且具有 `PTE_U` 权限的叶 PTE，会产生 page fault。RISC-V 将异常原因放入 `scause`、将故障虚拟地址放入 `stval`：13 表示 load page fault，15 表示 store/AMO page fault。内核若确认地址合法，就以 `PGROUNDDOWN(stval)` 为页首地址，分配 4096 字节物理页、清零并以 `PTE_R|PTE_W|PTE_U` 映射；随后从原指令返回，CPU 会重新执行原来的访问。

```text
用户访问未映射的合法 sbrk 地址
           │
           ▼  scause=13 或 15，stval=fault VA
usertrap ──► lazyalloc(p, stval)
                 │ 验证地址 / 分配 / 清零 / mappages
                 ▼
            usertrapret
                 │
                 ▼
      原用户指令重试，访问新页面成功
```

### 4.2 合法地址与保护页边界

不能把任意 page fault 都解释为“需要新页面”。实现要求同时满足：

- `va < p->sz`：地址必须位于进程通过 `sbrk` 或已有映像保留的范围；
- `PGROUNDDOWN(va) >= PGROUNDUP(p->trapframe->sp)`：地址不能位于当前用户栈所在页的下方。该下方页是 `exec` 建立的 guard page，必须保持无用户访问权限；
- `kalloc()` 必须成功；失败时使进程被杀死，而不是继续返回用户态；
- 目标地址不能已经有有效 PTE。正常映射不应重复建立，guard page 的无用户映射也不能被错误覆盖。

不满足条件时，`lazyalloc()` 返回失败，`usertrap()` 设置 `p->killed=1`，随后沿现有退出路径终止用户进程；内核本身不会 panic。

### 4.3 稀疏页表带来的连锁影响

延迟分配使 `[0, p->sz)` 内的一部分 PTE 缺失或无效，原先假定“范围内每页都存在”的代码必须调整：

| 场景 | 原先假设 | 本实验处理 |
| --- | --- | --- |
| `sbrk(-n)` / 进程退出 | `uvmunmap` 遇到缺页会 panic | 跳过缺失或无效 PTE，仅释放实际映射的页 |
| `fork()` | `uvmcopy` 认为父进程每页都有叶 PTE | 跳过未分配页，让子进程同样保留稀疏布局 |
| `read/write` 等系统调用 | `copyin/copyout/copyinstr` 查不到物理地址直接失败 | 对当前进程、合法但尚未映射的页调用同一 `lazyalloc()` 后重试地址翻译 |
| `exec` 装载新页表 | `copyout` 传入的未必是当前进程页表 | 仅当传入页表等于 `myproc()->pagetable` 时才延迟分配，避免错误修改旧进程页表 |

最后一项很重要。`exec` 在创建新页表时也调用 `copyout` 写入参数字符串，但该页表已经由 `exec` 显式分配栈和参数空间；不应把它当作当前进程的惰性堆页。

## 5. 核心实现

### 5.1 改造 `sys_sbrk`

`sys_sbrk()` 返回旧 `p->sz` 的语义保持不变。增长时只计算并保存 `newsz`，处理无符号溢出和 `MAXVA` 上界，不再调用 `growproc()`。缩小时使用 `uvmdealloc()` 从旧边界退到新边界；由于 `uvmunmap()` 已能忽略尚未映射的页，实际已分配页会释放，而从未触及的预留页无需释放。

```c
if(n < 0){
  uint64 shrink = (uint64)(-(n + 1)) + 1;
  if(shrink > p->sz)
    return -1;
  p->sz = uvmdealloc(p->pagetable, p->sz, p->sz - shrink);
} else {
  uint64 newsz = p->sz + n;
  if(newsz < p->sz || newsz >= MAXVA)
    return -1;
  p->sz = newsz;
}
```

`(uint64)(-(n + 1)) + 1` 避免直接对最小负 `int` 取负时产生溢出。

### 5.2 统一的 `lazyalloc`

在 `kernel/vm.c` 增加 `lazyalloc(struct proc *p, uint64 va)` 并在 `kernel/defs.h` 声明。它是页故障路径和内核用户复制路径共享的唯一分配入口：先检查边界与现有 PTE，再 `kalloc()`、`memset(..., 0, PGSIZE)`、`mappages()`。若 `mappages` 失败，会立即 `kfree` 刚分配的页，避免泄漏。

```c
if(va >= p->sz || a < PGROUNDUP(p->trapframe->sp))
  return -1;
if((pte = walk(p->pagetable, a, 0)) != 0 && (*pte & PTE_V))
  return -1;
if((mem = kalloc()) == 0)
  return -1;
memset(mem, 0, PGSIZE);
if(mappages(p->pagetable, a, PGSIZE, (uint64)mem,
            PTE_R | PTE_W | PTE_U) != 0){
  kfree(mem);
  return -1;
}
```

### 5.3 用户页故障处理

在 `usertrap()` 中，系统调用和设备中断分支之后、原“unexpected scause”分支之前加入：

```c
} else if(r_scause() == 13 || r_scause() == 15){
  if(lazyalloc(p, r_stval()) < 0)
    p->killed = 1;
}
```

放在这里使真实设备中断仍由 `devintr()` 优先处理，而其他异常仍保持原有的诊断输出和杀死进程行为。映射成功时不改变 `epc`，`usertrapret()` 会返回故障指令，硬件自然重试该指令。

### 5.4 `uvmunmap`、`uvmcopy` 与系统调用缓冲区

`uvmunmap()` 对 `walk()==0` 或无效 PTE 改为 `continue`；对存在且有效的叶 PTE 仍按原逻辑检查并在需要时释放。`uvmcopy()` 同样跳过父页表中未实际映射的页面，因此 `fork()` 不会因惰性页而 panic，并且子进程在日后首次访问这些页时自行分配。

`copyout`、`copyin` 和 `copyinstr` 在 `walkaddr()` 返回 0 后，若参数页表就是 `myproc()->pagetable`，调用 `lazyalloc(myproc(), va0)` 后再次 `walkaddr()`。这让文件读入到惰性缓冲区、从惰性缓冲区写出、以及读取惰性地址中的字符串都能工作；若地址非法或不是当前进程页表，则仍按原语义返回 `-1`。

## 6. 实际测试记录与分析

### 6.1 Red 阶段

原始基线执行 `make grade` 时，GCC 13 在 `user/sh.c` 报出：

```text
error: infinite recursion detected [-Werror=infinite-recursion]
```

完成环境兼容处理、但尚未实现 Lazy 功能时，实际运行：

```text
$ ./grade-lab-lazy 'lazy: map' 'lazy: unmap'
lazy: map: FAIL
lazy: unmap: FAIL
```

这说明测试确实能区分“仍然使用原有立即分配策略”与题目所要求的稀疏地址空间行为。

### 6.2 Green 阶段

完成 `lazyalloc`、页故障路径、稀疏页处理和复制路径后，重跑同一命令：

```text
== Test   lazy: map ==
  lazy: map: OK
== Test   lazy: unmap ==
  lazy: unmap: OK
```

`lazy: map` 验证首次访问会按需映射；`lazy: unmap` 同时覆盖缩小后释放、非法访问被杀死及内存耗尽等专用情形。

### 6.3 全量回归

随后实际执行：

```text
$ ./grade-lab-lazy usertests
== Test usertests == (236.7s)
```

评分脚本逐项输出 `OK`，其中包括：

- `pgbug`、`sbrkbugs`、`sbrkmuch`、`sbrkfail`、`sbrkarg`：`sbrk` 增长、缩小、失败和边界；
- `stacktest`：用户栈下方保护页；
- `copyin`、`copyout`、`copyinstr1/2/3`、`rwsbrk`：惰性用户地址参与内核数据复制；
- `forkfork`、`forkforkfork`、`forktest`：包含进程复制的路径；
- `mem`、`pipe1`、文件系统和目录相关测试：通用内核功能没有回归。

236.7 秒低于官方脚本设定的 300 秒上限。Lazy 实验提交时的 `time.txt` 已按本人确认的实际投入时间写入单个整数 `10`；随后将运行最终 `make grade`，报告只会记录其真实输出。

最终执行 `make grade` 的实际结果为：

```text
== Test time ==
time: OK
Score: 119/119
```

因此 Lazy 专项、全部评分脚本列出的 `usertests` 项以及 `time.txt` 均已在同一轮官方评分中通过。

## 7. 实验结论与反思

本实验完成了延迟页分配的完整基础闭环：`sbrk` 只保留虚拟范围，用户态首次访问由 page fault 驱动真实分配；非法地址、保护页和内存耗尽不会被误映射；稀疏页能够安全地被释放和复制；系统调用中的用户缓冲区无需先由用户指令触发缺页，也可以按需分配。

最重要的理解是 `p->sz` 是“进程允许使用到哪里”的逻辑边界，而 PTE 是“这一页是否已经兑现为物理内存”的状态。两者分离后，所有遍历用户地址范围的内核路径都必须允许 PTE 缺失；否则看似无关的 `fork`、`exit` 或文件 I/O 都会因为隐含的“每页存在”假设而失败。统一 `lazyalloc()` 使这些路径对合法缺页采用相同的验证、清零、映射和失败处理规则，减少了重复和不一致。

# xv6 Page tables 实验报告

## 1. 实验信息与报告依据

| 项目 | 内容 |
| --- | --- |
| 课程与实验 | MIT 6.S081 2020，Lab: page tables |
| 实验范围 | 官方基础任务：页表打印、每进程内核页表、简化 `copyin/copyinstr` |
| 姓名 | 陈南 |
| 运行环境 | Windows WSL2 + Ubuntu 24.04 |
| 模拟器 | QEMU 8.2.2（RISC-V virt） |
| 交叉编译器 | `riscv64-linux-gnu-gcc` 13.3.0 |
| xv6 基线 | 官方 `pgtbl` 分支 |
| 实际投入时间 | 15 小时（见根目录 `time.txt`） |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020> |

本报告依据 MIT 官方 Page tables 实验说明、课程项目的报告要求和本机真实执行记录撰写。实验只完成官方基础要求；没有把 super-pages、突破 PLIC 地址上限、取消空指针映射等 optional challenge 项目计入成果。为避免将不可复现的内容写成实验事实，本文只记录实际终端输出和实际执行过的评分命令；未提供的截图不会被虚构。

## 2. 实验目标与提交要求

本实验的目标是理解 xv6 的 Sv39 页表结构，并通过修改内核，让内核能够在每个进程自己的内核页表中直接访问该进程的用户虚拟地址。对应的基础任务如下：

1. 实现 `vmprint(pagetable_t)`，按官方格式递归输出第一个用户进程在 `exec()` 后的页表；
2. 为每个进程维护独立的内核页表和内核栈，调度器切换进程时同步切换 `satp`；
3. 把用户映射镜像到该进程的内核页表，分别以 `copyin_new`、`copyinstr_new` 替代原先手工走页表的实现；
4. 在 `answers-pgtbl.txt` 回答两道思考题，在 `time.txt` 填写单个整数小时数，并用 `make grade`/`grade-lab-pgtbl` 验证。

完成后应提交的核心内容是：官方 xv6 源码历史、个人的内核修改、`answers-pgtbl.txt`、`time.txt`、本报告和课程要求的仓库链接。评分脚本、构建产物和 QEMU 临时输出不作为报告中的伪造证据。

## 3. 实验准备、基线与工作流程

### 3.1 阅读范围

开始编码前阅读了官方实验页面以及下列源文件：

- `kernel/memlayout.h`：UART、VIRTIO、CLINT、PLIC、内核和 trampoline 的虚拟地址布局；
- `kernel/vm.c`：页表创建、遍历、映射、用户内存分配与复制函数；
- `kernel/kalloc.c`：页粒度物理内存分配与释放；
- `kernel/proc.c` 与 `kernel/proc.h`：进程、内核栈、调度器和进程生命周期；
- `kernel/vmcopyin.c`：题目要求调用的 `copyin_new` 与 `copyinstr_new`；
- `kernel/virtio_disk.c`：驱动在进程内核栈上访问局部缓冲区的地址翻译点。

### 3.2 可复现实验顺序

1. 在官方 `pgtbl` 基线上创建隔离分支 `solution-pgtbl`；
2. 先构建、启动 QEMU，确认基础系统可以进入 xv6 shell；
3. 先实现并评分 `vmprint`，再实现每进程内核页表并运行 `usertests`；
4. 最后在 `userinit`、`fork`、`exec`、`sbrk` 对应的内存增长/收缩路径维护用户映射镜像；
5. 每完成一个阶段运行 focused grader；最后运行手动全量 `usertests`、检查答案和时间文件；
6. 审查改动、提交，再推送到本人的 GitHub 仓库对应实验分支。

这种顺序很重要：若一开始同时改动页表打印、调度器、内存扩展和 `copyin`，出现页故障时难以判断是输出格式、内核映射、用户映射还是地址权限的问题。

### 3.3 Ubuntu 24.04 的构建兼容处理

当前工具链会把 xv6 `user/sh.c` 中教学用的递归结构诊断为 `-Winfinite-recursion`；项目默认又启用了 `-Werror`，因此原始基线无法构建。为保留其他警告为错误的要求，`Makefile` 只增加 `-Wno-error=infinite-recursion`，不关闭整个警告系统。

QEMU 启动时还需要在 `kernel/start.c` 配置一个覆盖可用物理内存的 R/W/X NAPOT PMP 项。没有该配置时，QEMU 能启动但用户态程序无法正常完成启动验证；配置后 xv6 可稳定进入 shell。该兼容性改动独立于本实验的页表算法，不改变 Page tables 的任务逻辑。

此外，WSL 中的 QEMU 8.2 默认单线程 TCG 执行使全量 `usertests` 接近评分器固定的 300 秒上限。`Makefile` 的 `QEMUOPTS` 因而加入 `-accel tcg,thread=multi`，仅改变模拟器的执行方式，不改变内核、用户程序或官方评分脚本。每次因超时而被强制结束后，必须先执行 `make clean` 重建可写的 `fs.img`；否则 `bigdir` 遗留的 `x00` 等目录项会污染下一次测试并制造假失败。

## 4. 相关原理

### 4.1 Sv39 的三级页表

RISC-V Sv39 把一个页表项（PTE）组织为三级树。虚拟地址中的 VPN[2]、VPN[1]、VPN[0] 各选出一层 512 项页表中的一个条目，最低 12 位是页内偏移。非叶节点的 PTE 指向下一层页表页；叶节点的 PTE 含有物理页号和 `PTE_R/W/X/U/V` 等标志。

```text
虚拟地址 VA
┌───────────┬───────────┬───────────┬──────────┐
│ VPN[2] 9b │ VPN[1] 9b │ VPN[0] 9b │ offset   │
└─────┬─────┴─────┬─────┴─────┬─────┴──────────┘
      │           │           │
   第 2 层      第 1 层      第 0 层（叶 PTE → 物理页）
```

`satp` 指定当前 hart 使用的页表根。仅仅修改内存中的 PTE 并不会自动让 CPU 使用该页表，因此调度器在切换到进程后必须写入该进程 `kpagetable` 的 SATP 值，并执行 `sfence_vma()` 清除可能已经缓存的旧地址翻译。

### 4.2 用户页表与内核页表的关系

原始 xv6 有一个全局内核页表，并为每个进程保存一个只包含用户空间、trampoline 和 trapframe 的用户页表。内核收到 `write(fd, user_buf, n)` 一类系统调用时，不能把 `user_buf` 直接当作内核指针解引用，只能先以软件方式走用户页表得到物理地址，再通过内核直接映射访问该物理页。

本实验后，每个进程有独立的内核页表。它既包含内核代码、设备和该进程内核栈，也在低地址区镜像同一进程用户页表的叶映射。这样，内核执行该进程时可直接使用用户虚拟地址；但镜像 PTE 必须去掉 `PTE_U`，否则在 supervisor mode 下该页不可访问。

```text
用户态：SATP = p->pagetable
  0 ── 用户代码 / 数据 / 堆 / 用户栈 ── PTE_U=1

陷入内核、调度该进程：SATP = p->kpagetable
  0 ── 同一批物理页的镜像 ──────────── PTE_U=0
  PLIC、设备、内核代码、物理内存直映、trampoline、该进程 kstack
```

镜像不是复制用户页的内容；它让两个页表的叶 PTE 指向同一个物理页。因此用户写入的数据能被内核看到，同时内核页表释放时绝不能释放这些用户物理页。

## 5. 任务一：按要求打印页表

### 5.1 设计

在 `kernel/vm.c` 中实现递归辅助函数 `vmprintwalk`。它顺序检查每个 PTE：无效项不输出；有效项输出当前层的缩进、索引、PTE 原始值和 `PTE2PA(pte)` 得到的物理地址。若 PTE 没有 `R`、`W`、`X` 任一叶权限，则把它视为指向下一层页表页的非叶项并递归。

`vmprint` 本身只输出根页表地址并从深度 1 开始递归。原型放入 `kernel/defs.h`，随后在 `kernel/exec.c` 即将返回 `argc` 前加入：

```c
if(p->pid == 1)
  vmprint(p->pagetable);
```

这样只打印 init 的页表，避免每次 `exec` 都污染终端并破坏评分脚本的期望格式。

### 5.2 核心实现

```c
static void
vmprintwalk(pagetable_t pagetable, int depth)
{
  for(int i = 0; i < 512; i++) {
    pte_t pte = pagetable[i];
    if(pte & PTE_V) {
      for(int j = 0; j < depth; j++)
        printf(" ..");
      printf("%d: pte %p pa %p\n", i, pte, PTE2PA(pte));
      if((pte & (PTE_R | PTE_W | PTE_X)) == 0)
        vmprintwalk((pagetable_t)PTE2PA(pte), depth + 1);
    }
  }
}
```

上述判断刻意不根据 `PTE_V` 以外的单一标志来区分叶项：Sv39 的叶项由至少一个 `R/W/X` 权限标志识别；没有这些权限的有效项才是下一级页表指针。

### 5.3 实际输出与验证

本机启动后记录到如下输出。物理地址由运行期页分配决定，和官方示例不同是正常现象；条目层次、索引和权限格式应一致。

```text
page table 0x0000000087f64000
 ..0: pte 0x0000000021fd8001 pa 0x0000000087f60000
 .. ..0: pte 0x0000000021fd7c01 pa 0x0000000087f5f000
 .. .. ..0: pte 0x0000000021fd841f pa 0x0000000087f61000
 .. .. ..1: pte 0x0000000021fd780f pa 0x0000000087f5e000
 .. .. ..2: pte 0x0000000021fd741f pa 0x0000000087f5d000
 ..255: pte 0x0000000021fd8c01 pa 0x0000000087f63000
 .. ..511: pte 0x0000000021fd8801 pa 0x0000000087f62000
 .. .. ..510: pte 0x0000000021fdb407 pa 0x0000000087f6d000
 .. .. ..511: pte 0x0000000020001c0b pa 0x0000000080007000
init: starting sh
```

执行 `./grade-lab-pgtbl pte` 的实际结果为：

```text
== Test pte printout == pte printout: OK (2.9s)
```

### 5.4 思考题一：页面含义

第 0 页映射 init 用户程序的代码和数据。第 2 页映射用户栈。第 1 页是用户栈下方的保护页：它仍是有效映射，但 `uvmclear` 清除了 `PTE_U`，所以用户态不能读写该页，试图越界访问会触发异常。相同答案已写入 `answers-pgtbl.txt`，便于官方检查脚本和阅卷读取。

## 6. 任务二：每进程内核页表

### 6.1 数据结构和页表构造

在 `struct proc` 中增加 `pagetable_t kpagetable`。`kvmmake()` 不再直接修改全局 `kernel_pagetable`，而是申请一页新的根页表，并映射 UART、VIRTIO、PLIC、内核代码、内核可用物理内存和 trampoline。`kvminit()` 仍用于建立没有运行用户进程时使用的全局页表，并额外保留 CLINT 映射。

把 CLINT 留在全局页表而不放进每进程页表有明确目的：用户虚拟地址增长必须小于 PLIC 的 `0x0c000000`。若每进程页表还预先占用低地址的 CLINT `0x02000000`，合法用户增长到该处会发生 `remap`，错误地把可用用户地址当作设备地址。全局内核页表在空闲调度阶段仍保留 CLINT 映射。

### 6.2 内核栈的生命周期

原始 xv6 在 `procinit` 中为所有进程预先建立内核栈映射；改为每个进程页表后，栈必须在 `allocproc` 时分配并映射到该进程的 `kpagetable`：

```c
p->kstack = KSTACK((int)(p - proc));
char *pa = kalloc();
if(pa == 0 || mappages(p->kpagetable, p->kstack, PGSIZE,
                       (uint64)pa, PTE_R | PTE_W) < 0) {
  ...
}
```

`freeproc` 先解除该内核栈映射并释放该栈物理页，再调用 `kvmfree` 释放页表页。`kvmfree` 与释放用户页表的 `freewalk` 的区别是：它只释放页表节点，不能释放叶项指向的内核代码、设备寄存器或用户物理页。

### 6.3 调度器切换

调度器选到可运行进程后，在 `swtch` 前加载其内核页表：

```c
w_satp(MAKE_SATP(p->kpagetable));
sfence_vma();
swtch(&c->context, &p->context);
```

进程让出 CPU 后，调度器重新执行 `kvminithart()`，恢复全局 `kernel_pagetable`。因此“没有进程在运行”和“正在内核中执行某个进程”两种状态均有合法的地址空间。

磁盘驱动的描述符数组是某进程内核栈上的局部缓冲区，不能再用全局页表的 `kvmpa` 翻译；代码相应改为传入 `myproc()->kpagetable`。这一步避免了驱动在当前进程内核栈上访问地址时翻译失败。

### 6.4 阶段性验证

完成每进程内核页表后，全量 `usertests` 已实际跑通一次；随后在下一任务继续加入用户映射镜像。这个阶段的价值是先证明 SATP 切换、内核栈映射和释放逻辑本身可用，再排查用户地址镜像问题。

## 7. 任务三：镜像用户映射并简化 copyin/copyinstr

### 7.1 `uvm2kvm` 的职责

新增 `uvm2kvm(upagetable, kpagetable, oldsz, newsz)`。它从 `PGROUNDUP(oldsz)` 开始逐页读取用户页表的有效叶 PTE，取得相同物理地址，以去掉 `PTE_U` 后的权限映射到进程内核页表。映射途中失败时，已建立的本次映射会被解除，函数返回 `-1`。

```c
if(newsz >= PLIC)
  return -1;
...
pa = PTE2PA(*pte);
flags = PTE_FLAGS(*pte) & ~PTE_U;
if(mappages(kpagetable, i, PGSIZE, pa, flags) != 0) {
  uvmunmap(kpagetable, oldsz, (i - oldsz) / PGSIZE, 0);
  return -1;
}
```

这里限制 `newsz < PLIC` 是题目要求：PLIC 的虚拟地址 `0x0c000000` 是内核最低的固定设备区域，用户空间若跨到这里会和内核映射重叠。清除 `PTE_U` 则满足 RISC-V 在 supervisor mode 访问镜像页的权限条件。

### 7.2 四个必须同步映射的位置

用户页表一旦变化，内核页表中的镜像也必须同时变化。本实现覆盖以下所有基础路径：

| 路径 | 用户页表变化 | 内核页表同步动作 |
| --- | --- | --- |
| `userinit` | 建立 init 的首个用户页 | 镜像 `[0, PGSIZE)` |
| `fork` | `uvmcopy` 复制父进程用户页 | 镜像子进程的 `[0, p->sz)` |
| `growproc` / `sbrk` 增长 | `uvmalloc` 新增页 | 镜像新增区间；失败时回滚用户分配 |
| `growproc` / `sbrk` 收缩 | `uvmdealloc` 释放页 | 仅解除内核镜像，不释放用户物理页 |
| `exec` | 创建和切换整套新用户映射 | 移除旧镜像，再镜像新映像 |

`exec` 的顺序尤其容易出错。参数字符串仍位于旧用户地址空间时，内核需要通过旧镜像执行 `copyinstr_new`。因此，代码先完成 ELF 装载和参数复制；仅在即将提交新进程映像时才移除旧镜像并建立新镜像。若新映射因内存不足失败，则重新镜像旧页表，防止当前进程继续执行时丢失内核侧的用户映射。

### 7.3 替换 copyin/copyinstr

`kernel/vm.c` 中原来手工循环 `walkaddr`、换算物理地址的两个函数被替换为题目指定的调用：

```c
int
copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len)
{
  return copyin_new(pagetable, dst, srcva, len);
}

int
copyinstr(pagetable_t pagetable, char *dst, uint64 srcva, uint64 max)
{
  return copyinstr_new(pagetable, dst, srcva, max);
}
```

不修改 `kernel/vmcopyin.c`，以满足官方提示。`copyin_new` 使用当前运行进程的内核页表，所以直接把用户虚拟地址作为内核可访问地址进行 `memmove`；`copyinstr_new` 同样直接按用户虚拟地址读取字符串。

### 7.4 思考题二：为什么需要溢出检查

以 `p->sz = 0x1000`、`srcva = 0x800`、`len = 0xfffffffffffff900` 为例。`srcva < p->sz` 成立；无符号加法溢出后，`srcva + len` 为 `0x100`，也小于 `p->sz`，所以前两个条件都不会返回 `-1`。但溢出后的和小于原始 `srcva`，`srcva + len < srcva` 为真，能够识别该非法范围。答案已同步写入 `answers-pgtbl.txt`。

## 8. 验证记录与结果分析

### 8.1 Focused grader

在最终代码编译后，已执行的 focused grader 结果如下：

```text
$ ./grade-lab-pgtbl pte
== Test pte printout == pte printout: OK (2.9s)

$ ./grade-lab-pgtbl count
== Test count copyin == count copyin: OK (4.4s)
```

第一项说明 `vmprint` 的格式、层级缩进、物理地址提取和只打印 init 页表的条件均符合评分脚本。第二项连续两次调用 `stats`，验证 `copyin_new` 与 `copyinstr_new` 的计数增量分别为评分器预期值，说明这两个新路径实际被系统调用使用。

### 8.2 手动全量 usertests

在 QEMU 的 xv6 shell 中运行 `usertests`，关键的 Page tables 相关用例依次通过：`copyin`、`copyinstr1`、`copyinstr2`、`copyinstr3`、`sbrkmuch`；随后文件系统、进程、内存等其余用例也通过，最后输出：

```text
test forktest: OK
test bigdir: OK
ALL TESTS PASSED
```

测试中可见的 `usertrap(): unexpected scause ...` 出现在 `sbrkbugs`、`kernmem`、`sbrkfail`、`stacktest` 等故意触发非法用户访问的用例中，且每个测试随后报告 `OK`，因此不是内核异常失败。

### 8.3 时限问题的定位与最终全量评分

初次使用默认单线程 TCG 时，全量 `usertests` 在约 305 秒被评分器终止，停在最后的 `bigdir` 附近；手动运行则输出 `ALL TESTS PASSED`。这说明问题发生在 QEMU 的模拟性能边界，而非某个 Page tables 测试断言。

调查后发现，超时导致 QEMU 被强制终止会让可写的 `fs.img` 留下 `bigdir` 创建的链接。若直接再次评分，`bigdir` 会在创建 `x00` 时因同名目录项存在而失败；这种失败不是页表错误。解决流程是先 `make clean` 重建镜像，再采用 QEMU 8.2 支持的多线程 TCG。评分脚本、`timeout=300` 和全部测试代码均保持原样。

最终从干净镜像执行官方入口命令：

```text
$ make clean
$ make grade
...
(247.5s)
== Test   usertests: copyin == usertests: copyin: OK
== Test   usertests: copyinstr1 == usertests: copyinstr1: OK
== Test   usertests: copyinstr2 == usertests: copyinstr2: OK
== Test   usertests: copyinstr3 == usertests: copyinstr3: OK
== Test   usertests: sbrkmuch == usertests: sbrkmuch: OK
== Test   usertests: all tests == usertests: all tests: OK
== Test time == time: OK
Score: 66/66
```

因此，本机以未修改的官方评分脚本在 300 秒限制内完成了全量验收。为保持可复现性，后续运行 Page tables 全量评分前应先清理构建镜像；不要为了绕过超时修改 `grade-lab-pgtbl` 的时间限制。

## 9. 修改文件清单

| 文件 | 修改目的 |
| --- | --- |
| `kernel/vm.c` | `vmprint`、`kvmmake`、`kvmfree`、用户映射镜像、`copyin/copyinstr` 调用替换 |
| `kernel/defs.h` | 声明 `vmprint`、`uvm2kvm`、`copyin_new`、`copyinstr_new` |
| `kernel/proc.h` | 在 `struct proc` 中加入每进程内核页表字段 |
| `kernel/proc.c` | 内核页表/内核栈生命周期、`userinit`/`fork`/`growproc` 同步、调度器切换 SATP |
| `kernel/exec.c` | 新映像提交时更新用户镜像，并在失败时恢复旧镜像 |
| `kernel/virtio_disk.c` | 用当前进程内核页表翻译驱动的栈上缓冲区 |
| `kernel/start.c`、`Makefile` | Ubuntu 24.04/QEMU 构建启动兼容处理，以及多线程 TCG 执行配置 |
| `answers-pgtbl.txt` | 两道官方思考题的书面答案 |
| `time.txt` | 实际投入时间 `15` |

没有修改官方明确提示不要改动的 `kernel/vmcopyin.c`、`kernel/stats.c`、`user/usertests.c` 和 `user/stats.c`。

## 10. 结论与收获

本实验完成了每进程内核页表和用户映射镜像的基本设计。其核心不是简单地多创建一张页表，而是让页表、内核栈、SATP、设备访问和进程生命周期在同一时刻保持一致：进程被调度时必须使用自己的内核页表；用户内存被增长、复制、替换或释放时，内核镜像也必须同步；释放内核页表时不能误释放共享的用户物理页。

通过 `vmprint` 的树形输出，可以把 Sv39 的抽象三级索引与具体 PTE 对应起来。通过 `copyin_new` 的替换，可以看出地址翻译开销被移到了映射维护阶段：系统调用复制数据时变为直接访问，但 `fork`、`exec` 和 `sbrk` 必须承担保持镜像正确的责任。最后，PLIC 上限与 `PTE_U` 位说明虚拟地址布局和权限不是附属细节，而是该优化能否正确工作的边界条件。

## 11. 复现命令

在 Page tables 实验分支根目录中可使用：

```bash
make clean
make qemu
# 在 xv6 shell 内：usertests

./grade-lab-pgtbl pte
./grade-lab-pgtbl count
./grade-lab-pgtbl usertests
make grade
```

退出 QEMU 使用 `Ctrl-a x`。运行提交工具前先检查 `git status`，确保源文件、`answers-pgtbl.txt`、`time.txt` 和报告都被跟踪；不要把 QEMU 的 `fs.img`、对象文件或个人 API key 一并提交。

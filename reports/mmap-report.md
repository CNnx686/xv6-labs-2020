# xv6 mmap（内存映射）实验报告

## 1. 实验信息与依据

| 项目 | 内容 |
| --- | --- |
| 课程与实验 | MIT 6.S081 / 6.828 2020，Lab: mmap |
| 姓名 | 陈南 |
| 起始基线 | 官方 `origin/mmap`，提交 `82bc3d5` |
| 实现分支 | `solution-mmap` |
| 环境 | Windows + WSL2 + Ubuntu 24.04，QEMU 8.2.2，RISC-V `virt` |
| 交叉编译器 | `riscv64-linux-gnu-gcc` 13.3.0 |
| 实际投入时间 | 13 小时（根目录 `time.txt` 的唯一内容） |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020> |

本报告依据课程项目说明中“提交实验报告、注明相关代码与结果分析”的要求、MIT 官方 mmap 实验说明、未改动的 `grade-lab-mmap`、当前实现和实际终端输出编写。报告参考既有实验报告的组织方式，但不复制其他人的实现说明或文字。未保存运行截图，故只记录可复现的命令与已实际出现的输出。

## 2. 目标、范围与评分

本实验在 xv6 中增加文件内存映射接口：

1. `mmap(addr, length, prot, flags, fd, offset)`：本实验只支持 `addr=0`、`offset=0`，由内核选址；支持 `PROT_READ`、`PROT_WRITE` 及其组合，支持 `MAP_SHARED` 与 `MAP_PRIVATE`。
2. `munmap(addr, length)`：解除一段映射；只需处理 VMA 开头、结尾或完整区域，不实现中间打洞。
3. 页面必须在首次访问时才从文件装入；不能在 `mmap` 调用中预先分配全部物理页。
4. `MAP_SHARED` 的可写页解除映射时应写回文件；进程 `exit` 必须清理映射；`fork` 后子进程应继承 VMA 并能独立按需读入页面。

未实现官方 optional challenge：不同进程共享同一物理页、直接复用 buffer cache 页面、将 lazy allocation 与 mmap 合并、按需 `exec` 和页换入换出。

官方评分满分为 **140 分**：`mmaptest` 的 mmap 文件、private、只读、读写、dirty、未映射解除、双文件、fork 八项合计 120 分，`usertests` 19 分，`time.txt` 1 分。`mmaptest` 与 `usertests` 的脚本时限分别为 180 秒和 300 秒；评分脚本及 `gradelib.py` 均保持官方原样。

## 3. 红绿测试与实际结果

### 3.1 基线与逐步失败点

官方基线的首次 `make grade` 在本机 GCC 13 下先被教学版 shell 的递归告警阻断，未到达 mmap 测试。为保证工具兼容性，Makefile 仅在编译器识别该诊断时加入 `-Wno-error=infinite-recursion`；同时在机器态返回 supervisor mode 前配置 PMP，以适配 QEMU 8.2.2 的权限检查。这两项均是本地工具链/模拟器适配，不改变 mmap 算法、官方测试或时间阈值。

随后按测试先行推进：先将官方 `mmaptest` 加入镜像，构建失败并明确报出 `mmap`、`munmap` 未声明；补齐系统调用 ABI 后，程序实际输出：

```text
mmap_test starting
test mmap f
mmaptest: mmap_test failed: mmap (1), pid=3
```

实现 VMA 登记但仍不分配页面后，第一次读映射地址触发 `scause=13` 的 load page fault；加入缺页装入后，测试推进到 `munmap (1)`，并在进程结束时暴露 `freewalk: leaf`。最后补齐解除映射、写回、exit 和 fork 生命周期后，官方程序完整通过。这些连续失败点分别验证了 ABI、懒加载和资源回收确实由新代码负责，而非测试被绕过。

### 3.2 最终实际输出

在 xv6 shell 中直接运行 `mmaptest`，得到：

```text
test mmap f: OK
test mmap private: OK
test mmap read-only: OK
test mmap read/write: OK
test mmap dirty: OK
test not-mapped unmap: OK
test mmap two files: OK
mmap_test: ALL OK
fork_test starting
fork_test OK
mmaptest: all tests succeeded
```

直接运行 `usertests` 的末尾输出为 `ALL TESTS PASSED`。最终重新执行完整原样脚本前，先检查：

```sh
git diff --exit-code -- grade-lab-mmap gradelib.py
make grade
```

在 `solution-mmap` 隔离分支中，实际评分末尾为：

```text
usertests: OK (256.5s)
time: OK
Score: 140/140
```

将实现合并到累计实验分支后，按 3.3 节的兼容配置再次执行同一脚本，最终得到 `usertests: OK (249.9s)` 与 `Score: 140/140`。因此 140/140 是当前工作树在本机执行未修改官方评分脚本的实测结果。

### 3.3 累计实验分支的兼容性复测

累计仓库保留了前序 file system 实验的双重间接块实现。若 mmap 构建无条件继承该实验的 `FSSIZE=200000` 与大 `MAXFILE`，`usertests` 的 `writebig` 会按数万块文件上限运行，本机在评分脚本固定的 300 秒内超时；若只把文件系统映像缩回 1000 块而仍保留大 `MAXFILE`，则会出现 `panic: balloc: out of blocks`。这两种结果都不是 mmap 功能错误，也不能通过修改评分脚本掩盖。

最终采用按 `LAB_FS` 条件隔离的构建容量：file system 实验保持 200000 块映像和双重间接块上限；mmap 构建使用 1000 块映像，并把常规文件上限限制为单间接范围。当前 inode 为给双重间接地址预留一个槽而使用 11 个直接块，故该范围为 267 块；它足以覆盖原始 usertests 的 `writebig`，且不改变 mmap 的任何接口或语义。`mkfs` 目标已通过 Makefile 的 `XCFLAGS` 自动继承对应 `LAB_*` 宏，因此生成映像与内核使用同一容量配置。

此外，累计分支的 `proc.c` 始终包含 mmap 辅助函数，即使当前构建目标是 file system 实验也会引用 `PROT_*` 和 `MAP_*` 常量。因此这些内核常量不再仅在 `LAB_MMAP` 下定义；数值不变，只是让所有 LAB 配置都能编译。实际执行 `make LAB=fs clean && make LAB=fs` 已成功完成，用于验证该兼容性。

实际复测命令仍是未加参数、未改脚本的：

```sh
make grade
```

末尾输出为：

```text
usertests: OK (249.9s)
time: OK
Score: 140/140
```

## 4. 总体设计与修改范围

| 文件 | 职责 |
| --- | --- |
| `kernel/proc.h` | 定义容量为 16 的 `struct vma` 表，保存地址、长度、保护位、共享标志和文件引用。 |
| `kernel/syscall.h`、`kernel/syscall.c` | 在最终集成分支中分配并分派 `SYS_mmap=23`、`SYS_munmap=24`；22 号已由前序 file system 实验的 `symlink` 保留。 |
| `user/user.h`、`user/usys.pl` | 向用户态导出两个系统调用。 |
| `kernel/sysfile.c` | 校验 mmap 参数、分配 VMA、处理 munmap 参数。 |
| `kernel/proc.c` | 执行缺页装入、解除映射及写回，处理 exit/fork 的 VMA 生命周期。 |
| `kernel/trap.c` | 将用户 load/store page fault 路由到 mmap 缺页处理。 |
| `kernel/defs.h` | 导出 VMA 辅助函数和只读页表查询接口。 |
| `Makefile`、`kernel/start.c` | 打包 `mmaptest` 与本机 GCC/QEMU 兼容。 |
| `time.txt`、`reports/mmap-report.md` | 记录真实用时和本报告。 |

每个进程使用固定数组 `vmas[16]`，符合官方“无内核动态分配器时可用固定大小 VMA 表”的建议。一个 VMA 保存：

```c
struct vma {
  uint64 addr;
  uint64 length;
  int prot;
  int flags;
  struct file *f;
  int used;
};
```

`mmap` 从 `TRAPFRAME` 下方自高向低找连续、页对齐的空闲区，并保证不低于 `PGROUNDUP(p->sz)`；因此不与普通堆/栈用户内存和 trampoline/trapframe 冲突。映射长度按页向上取整，调用 `filedup()` 持有独立文件引用，使用户即使 `close(fd)` 后映射仍有效。

## 5. 系统调用与懒缺页

`sys_mmap()` 先取得六个参数并拒绝：非零 `addr` 或 `offset`、零长度、非 inode fd、非法保护组合、非 shared/private 标志，以及“对只读 fd 创建 MAP_SHARED|PROT_WRITE”的请求。`MAP_PRIVATE|PROT_WRITE` 则允许使用只读 fd，因为修改不会回写文件。找到空闲 VMA 后只写入元数据并 `filedup(f)`；它不会调用 `kalloc`、`readi` 或 `mappages`，故大文件映射建立时间不随文件页数线性增长。

用户访问未装入页会进入 `usertrap()` 的 scause 13（load）或 15（store）分支。`mmap_pagefault()` 先对 fault address 作 `PGROUNDDOWN`，查找覆盖该页的 VMA，然后：

1. `kalloc()` 一页并先清零，以保证文件末尾以后的映射字节为零；
2. 锁住 VMA 文件的 inode，调用 `readi(ip, 0, pa, page_va-vma->addr, PGSIZE)` 读取相对偏移；
3. 依据 `prot` 生成 `PTE_U | PTE_R` 和可选 `PTE_W`，再调用 `mappages()`；
4. 任何失败都释放新页并回到原有 killed 路径。

由于累计分支同时保留 COW 实验，store page fault 的处理顺序必须先尝试 `cowbreak()`：已有的 COW 页会被复制并恢复可写；只有该页不是 COW 页时，才尝试按 VMA 执行 mmap 懒加载。否则 fork 后 shell、init 等普通进程的首次栈写入会被误判为“不属于 VMA 的 mmap 缺页”而退出。这一优先级不会改变单独 mmap 实验的行为，却保证 mmap 与 COW 的页故障语义可以共存。

这种路径解释了 `mmaptest` 中 1.5 页文件映射为 2 页时，后半页读取到零，同时也保证只读映射没有 `PTE_W`，写访问会按正常保护机制失败。

## 6. munmap、写回、exit 与 fork

`mmap_unmap()` 只接受页对齐且位于某个 VMA 开头或结尾的范围。它逐页查询 PTE：只有页面已实际装入且有效，才解除映射，因此“映射后从未访问”的懒页不会被 `uvmunmap()` 的“未映射”检查误杀。

对于 `MAP_SHARED` 且 `PROT_WRITE` 的有效页，函数在一个日志事务内锁定 inode，并以 `va-vma->addr` 作为偏移调用 `writei()` 回写物理页；之后用 `uvmunmap(..., 1, 1)` 解除映射并释放页面。基础要求允许回写所有已装入的共享可写页，不必检查 RISC-V dirty bit。完整解除时 `fileclose(vma->f)` 并清空 VMA；解除前缀时递增 `addr`、缩短 `length`，解除后缀时仅缩短 `length`。

`exit()` 在关闭普通文件描述符前，对每个有效 VMA 进行完整解除。因此 mmap 持有的文件引用可安全写回并关闭，页表释放时也不会遗留高地址叶子 PTE。`fork()` 仍只用原有 `uvmcopy()` 复制 `p->sz` 以下的常规内存；随后复制每个有效 VMA 并对对应文件 `filedup()`。子进程不共享父进程已经装入的 mmap 物理页，而是第一次访问时重新缺页读文件，这是官方基础范围明确允许的简化。

## 7. 结果分析、结论与反思

`mmaptest` 的 eight-item 输出覆盖了主要语义：文件内容与零填充、私有可写但不回写、只读 fd 对 shared write 的拒绝、close 后继续访问、shared 写回、前后缀局部解除、同时映射两个被 unlink 的文件，以及 fork 后父子 VMA 的文件引用与按需装入。`usertests` 通过说明新缺页分支不会把普通非法访问、进程创建、文件系统和内存管理的既有行为误认为 mmap 页面。

本实验的关键不变式是：每个 `filedup()` 恰好对应完整解除时的一次 `fileclose()`；每个有效 mmap PTE 在解除时恰好释放一次物理页；VMA 相对文件偏移永远由当前虚拟页减去当前 VMA 起始地址计算。前缀解除后必须同步更新 VMA 的起始地址，才能让后续页的写回偏移仍与原文件一致。

通过该实验可以看到，内存映射不是“把文件内容复制进内存”这么简单：VMA 负责描述尚未存在的页，page fault 才把描述兑现为页表和物理页；`munmap`、exit、fork 共同负责维持页、文件引用和磁盘内容的一致性。最终实测 140/140，且未用修改评分脚本或放宽时限来取得通过。

## 8. 参考资料

1. MIT PDOS. *Lab: mmap*. <https://pdos.csail.mit.edu/6.828/2020/labs/mmap.html>
2. MIT PDOS. *xv6-riscv*. <https://github.com/mit-pdos/xv6-riscv>
3. Iuriak. *OS-Xv6-Lab-2023*（仅参考报告组织和粒度，不复制内容）. <https://github.com/Iuriak/OS-Xv6-Lab-2023>

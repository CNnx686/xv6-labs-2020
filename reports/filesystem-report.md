# xv6 File system（文件系统）实验报告

## 1. 实验信息与报告依据

| 项目 | 内容 |
| --- | --- |
| 课程与实验 | MIT 6.S081 / 6.828 2020，Lab: file system |
| 实验范围 | 官方基础任务：Large files 与 Symbolic links；不实现 triple-indirect optional challenge |
| 姓名 | 陈南 |
| 运行环境 | Windows + WSL2 + Ubuntu 24.04 |
| QEMU | 8.2.2，RISC-V `virt` 平台 |
| 交叉编译器 | `riscv64-linux-gnu-gcc` 13.3.0 |
| 原样评分复验环境 | Ubuntu 22.04.5 云服务器（2 vCPU、2 GiB 内存），QEMU 8.2.2，`riscv64-linux-gnu-gcc` 11.4.0 |
| xv6 起始基线 | 官方 `origin/fs`，提交 `74a81c6` |
| 实现分支 | `solution-fs` |
| 实际投入时间 | 13 小时（根目录 `time.txt` 的唯一内容） |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020> |

本报告以课程项目说明中“提交实验报告和源码、在报告中记录实验相关参数”的要求、MIT 官方 File system 实验说明、官方 `grade-lab-fs` 的测试项目、当前工作树的源代码以及本机实际运行输出为依据。报告参考既有 xv6 报告的组织层次，但所有叙述、实现分析和结果均针对本次实验独立编写。没有保存运行截图，因此不把截图或未发生的输出当作证据。

## 2. 实验目标、范围与评分

本实验要求在 xv6 的磁盘文件系统上完成两项扩展。

1. **支持大文件。** 现有 inode 只有 12 个直接块指针和 1 个一级间接块指针，最多只能映射 268 个数据块。需要将 inode 的最后两个槽位改为一级间接块和二级间接块，使一个文件最多可寻址 `11 + 256 + 256 * 256 = 65803` 个数据块，并在删除或截断文件时完整回收二级索引树。
2. **支持符号链接。** 增加 `symlink(target, path)` 系统调用、文件类型 `T_SYMLINK` 与 `O_NOFOLLOW` 打开标志。默认 `open()` 应沿链接解析到目标；指定 `O_NOFOLLOW` 时应返回链接 inode 本身；循环链接必须在有限深度后失败而不是无限递归。

官方脚本满分为 **100 分**：`bigfile` 40 分，`symlinktest` 的普通/并发两项各 20 分，完整 `usertests` 19 分，`time.txt` 1 分。评分脚本指定的单项超时分别为 180 秒、20 秒和 360 秒；这些限时属于脚本的一部分，本实验没有修改该脚本。

## 3. 环境、起点与红绿测试

### 3.1 起始状态

从官方 `fs` 分支创建隔离工作树后，先运行 `make grade`。基线中：

| 项目 | 基线实际现象 | 原因 |
| --- | --- | --- |
| `bigfile` | 只写到 268 块即结束，测试失败 | inode 仅有直接块和一级间接块。 |
| `symlinktest` | 无法执行 | 尚未实现 `symlinktest` 用户程序与系统调用。 |
| 完整 `usertests` | `ALL TESTS PASSED` | 原有小文件系统功能未损坏。 |
| `time` | 失败 | 尚未写入真实用时。 |
| 总分 | `19/100` | 只有完整回归通过。 |

Ubuntu 24.04 的 GCC 13 会把教学版 shell 的递归告警在 `-Werror` 下升级为构建错误；保留前序实验已验证的最小兼容设置，只对 `-Winfinite-recursion` 取消“警告即错误”，其他警告仍作为错误处理。为使本机 QEMU 正确启动，还在 `start.c` 配置 PMP，使 supervisor mode 可访问 xv6 所用物理内存。这些仅是本机工具链/模拟器适配，不改变文件系统算法、测试逻辑或官方评分脚本。

### 3.2 实现后实际验证

实现完成后，采用“编译、针对性功能、完整回归”三个层次验证：

```sh
make qemu
# xv6 shell 中依次执行
bigfile
symlinktest
usertests
```

实际观察到的关键末尾输出如下：

```text
bigfile
..................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................
wrote 65803 blocks
bigfile done; ok

symlinktest
symlinktest: symlinks OK
symlinktest: concurrent symlinks OK

usertests
...
ALL TESTS PASSED
```

`bigfile` 的“写入 65803 块后再读回”同时覆盖跨越直接块、一级间接块、二级间接块边界的映射；完整 `usertests` 还会覆盖创建、截断、链接、目录和大写入等既有文件系统路径。测试中出现的若干 `usertrap(): unexpected scause` 行属于 `usertests` 有意触发的非法访问用例，其后对应测试均输出 `OK`，最终以 `ALL TESTS PASSED` 收束。

在本 Windows/WSL2 的 TCG 纯软件模拟环境中，未修改的 `make grade` 对 `bigfile` 会超过脚本固有的 180 秒限制；单独直接运行同一测试已如上自然完成。完整 `usertests` 也可自然完成，但耗时超过脚本 360 秒限制。因此，开发机上的脚本超时不能被写成“评分脚本全绿”；功能证据是上述完整自然运行结果，而原样评分的最终结论应以随后独立环境的复验为准。

为避免只凭推断记录，本实现完成后还重新执行了一整轮**未改动**的 `make grade`。该轮实际末尾输出如下：

```text
Timeout! running bigfile: FAIL (188.4s)
symlinktest: symlinks: OK
symlinktest: concurrent symlinks: OK
Timeout! usertests: FAIL (360.9s)
time: OK
Score: 41/100
```

因此，`41/100` 是本机原样评分脚本的实测分数，不是本实验功能的伪装满分；其中两项超时与单独自然完成的同一二进制结果并存，保留了该硬件模拟环境限制的完整证据。

### 3.3 独立服务器上的原样评分复验

为排除本机 TCG 性能造成的假阴性，在独立的 Ubuntu 22.04.5 云服务器（2 vCPU、2 GiB 内存）上复验。服务器发行版自带的 QEMU 6.2 不能正常启动当前实验基线，故仅在普通用户目录构建 QEMU 8.2.2；不替换系统软件包，也不修改 xv6 源码、`grade-lab-fs` 或测试超时。先执行下列检查确认官方脚本零差异，再仅以 `make` 命令行变量指定本次使用的 QEMU 二进制：

```sh
git diff --exit-code -- grade-lab-fs
make QEMU=/home/ubuntu/src/qemu-8.2.2-build/qemu-system-riscv64 grade
```

第二条命令没有编辑 Makefile 或评分脚本；其效果只相当于在本次运行中选择一个兼容的模拟器。启动冒烟测试先得到 `xv6 kernel is booting` 与 shell 提示符，随后原脚本的实际末尾输出为：

```text
running bigfile: OK (157.3s)
symlinktest: symlinks: OK
symlinktest: concurrent symlinks: OK
usertests: OK (277.3s)
time: OK
Score: 100/100
```

由此，`100/100` 是在独立服务器上执行未改动 `grade-lab-fs` 得到的可复现实测结果；Windows/WSL2 的 `41/100` 则保留为开发机性能受限的诊断记录。

## 4. 修改文件与总体设计

| 文件 | 修改职责 |
| --- | --- |
| `kernel/fs.h` | 重定义直接/间接块常量、最大文件大小，并扩大 inode 地址数组至 13 槽。 |
| `kernel/file.h` | 使内存 inode 的地址数组与磁盘 inode 一致。 |
| `kernel/fs.c` | 实现二级间接块寻址与递归式资源回收。 |
| `kernel/stat.h` | 新增 `T_SYMLINK` 文件类型。 |
| `kernel/fcntl.h` | 新增 `O_NOFOLLOW` 打开标志。 |
| `kernel/syscall.h`、`kernel/syscall.c` | 分配、注册 `SYS_symlink`。 |
| `kernel/sysfile.c` | 实现 `sys_symlink()`，并在 `sys_open()` 中解析符号链接。 |
| `user/user.h`、`user/usys.pl` | 向用户态导出 `symlink()` 包装函数。 |
| `Makefile` | 将 `symlinktest` 打入文件系统镜像；保留最小编译兼容设置。 |
| `kernel/start.c` | 本机 QEMU 的 PMP 启动兼容设置。 |
| `time.txt` | 记录确认的实际用时 13 小时。 |
| `reports/filesystem-report.md` | 本报告。 |

## 5. 大文件：二级间接块

### 5.1 inode 布局与容量推导

磁盘块大小 `BSIZE` 为 1024 字节，一个块可存放 `1024 / sizeof(uint) = 256` 个块号。为了维持磁盘 inode 的固定大小，地址数组仍为 13 项，只是调整含义：前 11 项为直接数据块，第 12 项为一级间接块，第 13 项为二级间接块。

```c
#define NDIRECT 11
#define NINDIRECT (BSIZE / sizeof(uint))
#define NDOUBLEINDIRECT (NINDIRECT * NINDIRECT)
#define MAXFILE (NDIRECT + NINDIRECT + NDOUBLEINDIRECT)

uint addrs[NDIRECT + 2];
```

容量计算为：

```text
直接块             11
一级间接块          256
二级间接块    256 × 256 = 65536
最大数据块数  11 + 256 + 65536 = 65803
```

对应地，`kernel/file.h` 的内存 inode 使用同样的 `addrs[NDIRECT + 2]`。若只修改磁盘 inode 而遗漏内存 inode，缓存读入/写回时将产生地址数组不一致，属于必须同时修改的布局不变式。

### 5.2 `bmap()` 的三级寻址路径

`bmap(ip, bn)` 的职责是将文件逻辑块号 `bn` 映射为磁盘数据块号；若路径中的索引块或数据块不存在，则分配、写日志并返回新块。

1. 当 `bn < NDIRECT` 时，使用 `ip->addrs[bn]`，路径保持原有直接块逻辑。
2. 减去 `NDIRECT` 后，若 `bn < NINDIRECT`，使用 `ip->addrs[NDIRECT]` 指向一级间接块，索引为 `a[bn]`。
3. 再减去 `NINDIRECT` 后，若 `bn < NDOUBLEINDIRECT`，使用 `ip->addrs[NDIRECT + 1]` 指向二级索引块：先用 `bn / NINDIRECT` 找到某个一级索引块，再用 `bn % NINDIRECT` 找到其中的数据块。

核心二级间接路径如下，两个 `bread()`/`brelse()` 分别管理二级索引块和被其指向的一级索引块：

```c
if((addr = ip->addrs[NDIRECT + 1]) == 0)
  ip->addrs[NDIRECT + 1] = addr = balloc(ip->dev);
dbp = bread(ip->dev, addr);
a = (uint*)dbp->data;
if((addr = a[bn / NINDIRECT]) == 0) {
  a[bn / NINDIRECT] = addr = balloc(ip->dev);
  log_write(dbp);
}
brelse(dbp);

bp = bread(ip->dev, addr);
a = (uint*)bp->data;
if((addr = a[bn % NINDIRECT]) == 0) {
  a[bn % NINDIRECT] = addr = balloc(ip->dev);
  log_write(bp);
}
brelse(bp);
return addr;
```

写入索引数组后立即 `log_write()`，保证元数据修改进入 xv6 日志事务；仅把内存数组改掉而不记日志，会在崩溃恢复时留下不一致的块分配状态。

### 5.3 `itrunc()` 的完整回收

分配二级索引树后，截断必须按反方向释放：对二级索引块的每个非零条目，先读取其一级索引块，释放其中每个数据块；再释放该一级索引块；全部完成后释放二级索引块并把 `ip->addrs[NDIRECT + 1]` 清零。

回收顺序可以概括为：

```text
数据块 → 一级间接块 → 二级间接块 → inode 槽位置零
```

该顺序避免了先丢失一级索引块地址、从而无法回收其数据块的泄漏。原有直接块和一级间接块的释放逻辑保留不变，因而空文件、小文件和跨边界大文件都保持正确。

## 6. 符号链接

### 6.1 系统调用链路

系统调用号 `22` 被赋给 `SYS_symlink`，并在内核分发表注册 `sys_symlink`；`user/usys.pl` 生成用户态陷入包装函数，`user/user.h` 提供声明。由此用户程序可直接调用：

```c
symlink(target, path);
```

`sys_symlink()` 通过 `argstr()` 读取目标与链接路径，在事务中调用 `create(path, T_SYMLINK, 0, 0)` 创建一个类型为 `T_SYMLINK` 的 inode，并将目标路径的字符串（含结尾 `\0`）写入该 inode 的数据块。写入完成或异常退出前都通过 `iunlockput()` 释放 inode，并以 `end_op()` 结束日志事务。

符号链接的内容是一个路径字符串，而不是目标 inode 编号。这使链接可指向尚不存在的路径、跨目录的相对路径或另一个链接，符合 Unix 符号链接的按名称解析特性。

### 6.2 `open()` 的跟随规则

`sys_open()` 在 `namei(path)` 获得 inode 并 `ilock(ip)` 后，增加解析循环：

```c
for(int depth = 0; ip->type == T_SYMLINK && !(omode & O_NOFOLLOW); depth++) {
  if(depth >= 10 || readi(ip, 0, (uint64)path, 0, MAXPATH) < 0) {
    iunlockput(ip);
    end_op();
    return -1;
  }
  iunlockput(ip);
  if((ip = namei(path)) == 0) {
    end_op();
    return -1;
  }
  ilock(ip);
}
```

默认模式下，循环从链接 inode 中读出目标路径，释放旧 inode，再对目标重新执行 `namei()`；可连续解析链接链。`O_NOFOLLOW` 会让循环条件立即为假，所以 `open(link, O_NOFOLLOW)` 返回链接自身。深度到达 10 时返回 `-1`，从而使 A 指向 B、B 又指向 A 的循环安全结束。实现只在 `open()` 跟随链接，`link()`、`unlink()` 等其他系统调用保持原语义，符合官方基础任务范围；也不处理目录符号链接。

### 6.3 关键不变式与边界情况

1. 每个符号链接 inode 的 `type` 固定为 `T_SYMLINK`，其数据内容为以 `\0` 结束的目标路径。
2. 每一次替换 `ip` 前必须 `iunlockput()` 旧 inode；每个新 inode 在检查类型前必须 `ilock()`，防止锁泄漏和引用泄漏。
3. 只有不带 `O_NOFOLLOW` 的 `open()` 会跟随；带标志时不得意外解析目标。
4. 链接层数上限为 10，循环或异常长链必定返回失败而非让内核无限执行。

## 7. 结果分析

`bigfile` 输出 `wrote 65803 blocks`，正好等于推导得到的 `MAXFILE`，说明二级间接块在第 268 块之后继续工作，且末尾读回校验成功。若二级索引的除法/取模次序交换、inode 地址数组数量错误，通常会在跨过 268 块时崩溃、覆盖数据或提前退出；本次未出现这些现象。

`symlinktest` 的普通部分覆盖基本链接、目标解析、`O_NOFOLLOW`、非目标路径等语义；并发部分输出 `concurrent symlinks OK`，说明并发创建/解析时文件系统事务和 inode 锁定路径仍稳定。`usertests` 的最终成功进一步说明对 inode 布局、块分配、截断和 `open()` 的修改没有破坏原有用户程序。

本机原样执行 `make grade` 的实测分数为 `41/100`：`bigfile` 在 188.4 秒、`usertests` 在 360.9 秒由官方脚本判超时；两项符号链接和 `time.txt` 均为 `OK`。手工启动 QEMU 后，同一 `bigfile` 可自行完成至 65803 块，完整 `usertests` 也输出 `ALL TESTS PASSED`。因此可将差异定位为本机模拟性能与脚本固定时限的组合。随后在独立服务器上使用兼容 QEMU 8.2.2 运行同一份、零改动的脚本，`bigfile` 157.3 秒、`usertests` 277.3 秒，最终 `Score: 100/100`。没有放宽超时、没有编辑 `grade-lab-fs`，也没有把开发机的 `41/100` 掩盖为满分。

## 8. 实验结论与心得

本实验完成了 xv6 文件系统两处可组合的扩展：通过重新解释 inode 的固定地址槽位获得二级间接寻址能力，通过新增 inode 类型、系统调用和受限解析循环获得符号链接语义。

主要收获如下：

1. 文件系统元数据布局的改动必须同步覆盖磁盘结构、内存结构、映射和释放路径；只实现分配而遗漏 `itrunc()` 会形成长期磁盘块泄漏。
2. 二级间接块不是简单地“多一层数组”：每一层的分配、缓冲区释放和日志提交均是文件系统一致性的一部分。
3. 符号链接把“目录项到 inode”的普通名称解析扩展成受控的重复解析；资源释放顺序和循环上限是正确性的核心，而非附属细节。
4. 自动评分脚本的测试内容与本机性能阈值应当区分记录。开发机超时必须如实保留；应在独立环境复验，而不能修改评分脚本、放宽时限或伪造通过结果。本实验的服务器复验最终得到原样脚本 `100/100`。

## 9. 参考资料

1. MIT PDOS. *Lab: file system*. <https://pdos.csail.mit.edu/6.828/2020/labs/fs.html>
2. MIT PDOS. *xv6: a simple, Unix-like teaching operating system*. <https://github.com/mit-pdos/xv6-riscv>
3. Iuriak. *OS-Xv6-Lab-2023*（仅参考报告组织方式和讲解粒度，不复制内容）. <https://github.com/Iuriak/OS-Xv6-Lab-2023>

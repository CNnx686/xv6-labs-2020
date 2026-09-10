# xv6 Labs 2020 课程项目

本仓库是基于 MIT 6.S081 / 6.828（2020）RISC-V xv6 的课程设计实现，覆盖用户态工具、系统调用、页表、陷入、延迟分配、写时复制、用户级线程、锁优化、文件系统、内存映射和网络驱动共 11 个基础实验。

> 答辩原则：源码、中文报告和官方评分命令均可追溯；演示时在终端现场运行，不以截图或录屏替代结果。MIT 评分脚本、测试程序及其时限保持原样。

## 从哪里开始阅读

| 目标 | 入口 |
| --- | --- |
| 按实验定位代码、方案和命令 | [solutions/README.md](solutions/README.md) |
| 阅读十一份中文实验报告 | [reports/README.md](reports/README.md) |
| 查看后续实验的固定执行与提交流程 | [LAB_WORKFLOW.md](LAB_WORKFLOW.md) |
| 查看用户态实现 | [user/](user/) |
| 查看内核实现 | [kernel/](kernel/) |
| 查看各实验构建条件 | [Makefile](Makefile) |

## 仓库结构

| 目录/文件 | 作用 |
| --- | --- |
| `kernel/` | xv6 内核源码，以及页表、陷入、内存、锁、文件系统和网卡驱动实现 |
| `user/` | 用户态工具程序、系统调用接口和对应测试程序 |
| `notxv6/` | 多线程 Lab 使用的用户级线程、屏障和并发测试代码 |
| `solutions/` | 按 Lab 编排的“任务—命令—真实源码路径—方案—报告”导航，不重复复制源码 |
| `reports/` | 十一份中文实验报告，记录设计、验证、问题与分析 |
| `grade-lab-*`、`gradelib.py` | MIT 提供的评分脚本，保留原样 |
| `Makefile` | 使用 `LAB` 选择实验所需代码、用户程序和测试 |
| `time.txt`、`answers-*.txt` | 官方部分 Lab 所需的真实工时记录和书面问答 |

构建产生的 `fs.img`、`kernel/kernel`、目标文件、QEMU 输出、抓包文件与 Python 缓存均被忽略，不进入仓库。

服务器上的答辩运行日志也不进入 Git：它们是现场环境的运行产物。仓库保留可复现的源码、官方评分入口、中文方案、报告、书面问答与真实工时记录；在新环境中按本文的 `make LAB=<lab> grade` 即可重新验证。

## 环境准备

推荐使用 Ubuntu 22.04 或 24.04（WSL2 或 Linux 主机均可）。需要的工具：RISC-V 交叉编译器、QEMU、GNU make、Git 和 Python 3。

```bash
sudo apt update
sudo apt install -y build-essential git python3 qemu-system-misc \
  gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu

qemu-system-riscv64 --version
riscv64-linux-gnu-gcc --version
```

## 构建、进入 xv6 与退出

以下示例选择 lazy page allocation；其他 Lab 只需替换 `LAB` 值。

```bash
make clean
make LAB=lazy
make LAB=lazy qemu
```

启动后出现 xv6 的 `$` 提示符，即可执行该实验打入镜像的用户程序。退出 QEMU：先按 `Ctrl-a`，再按 `x`。

## 官方评分与答辩现场运行

```bash
make clean
make LAB=lazy grade
```

可用的 `LAB` 值如下：

```text
util  syscall  pgtbl  traps  lazy  cow  thread  lock  fs  mmap  net
```

答辩前应在性能足够的 Linux 主机逐项预运行；答辩现场可选择一到两个代表性实验重新运行并解释代码路径。不要编辑 `grade-lab-*`、`gradelib.py`、测试程序或评分时限来规避慢速环境。异常中断后先执行 `make clean`，避免可写的 `fs.img` 残留状态影响下一次评分。

## 按 Lab 导航

| Lab | 官方评分命令 | 方案与代码导航 | 中文报告 |
| --- | --- | --- | --- |
| Utilities | `make LAB=util grade` | [solutions/util](solutions/util/README.md) | [报告](reports/utilities-report.md) |
| System calls | `make LAB=syscall grade` | [solutions/syscall](solutions/syscall/README.md) | [报告](reports/system-calls-report.md) |
| Page tables | `make LAB=pgtbl grade` | [solutions/pgtbl](solutions/pgtbl/README.md) | [报告](reports/page-tables-report.md) |
| Traps | `make LAB=traps grade` | [solutions/traps](solutions/traps/README.md) | [报告](reports/traps-report.md) |
| Lazy allocation | `make LAB=lazy grade` | [solutions/lazy](solutions/lazy/README.md) | [报告](reports/lazy-page-allocation-report.md) |
| Copy-on-write fork | `make LAB=cow grade` | [solutions/cow](solutions/cow/README.md) | [报告](reports/copy-on-write-fork-report.md) |
| Multithreading | `make LAB=thread grade` | [solutions/thread](solutions/thread/README.md) | [报告](reports/multithreading-report.md) |
| Locks | `make LAB=lock grade` | [solutions/lock](solutions/lock/README.md) | [报告](reports/lock-report.md) |
| File system | `make LAB=fs grade` | [solutions/fs](solutions/fs/README.md) | [报告](reports/filesystem-report.md) |
| Mmap | `make LAB=mmap grade` | [solutions/mmap](solutions/mmap/README.md) | [报告](reports/mmap-report.md) |
| Network | `make LAB=net grade` | [solutions/net](solutions/net/README.md) | [报告](reports/network-report.md) |

## 上游、范围和许可

本项目基于 [MIT PDOS xv6-labs-2020](https://pdos.csail.mit.edu/6.828/2020/xv6.html)。原始 xv6 代码的许可见 [LICENSE](LICENSE)；本仓库新增的实验实现、导航文档和中文报告用于课程学习与答辩。上游原始提交作者会保留在 Git 历史中，不能也不应被误表述为本人的实验贡献。

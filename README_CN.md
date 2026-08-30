# xv6 Labs 2020 课程项目

本仓库记录基于 MIT 6.S081 / 6.828（2020）RISC-V xv6 的实验实现、中文实验报告与验证说明。

## 仓库内容

| 目录或文件 | 用途 |
| --- | --- |
| `kernel/` | xv6 内核源码与各实验的内核实现 |
| `user/` | 用户态程序、测试程序与用户态接口 |
| `reports/` | 11 个实验的中文实验报告，含实现思路、验证结果与分析 |
| `grade-lab-*`、`gradelib.py` | MIT 提供的本地评分脚本；保留原样，不作修改 |
| `Makefile` | 根据 `LAB` 选择对应实验构建与测试 |

构建生成的镜像、目标文件、QEMU 输出、抓包文件和 Python 缓存均被 `.gitignore` 排除，不进入提交。

## 实验与报告索引

详见 [reports/README.md](reports/README.md)。已完成的实验包括 utilities、system calls、page tables、traps、lazy page allocation、copy-on-write fork、multithreading、locks、file system、mmap 和 network。

## 环境要求

- Ubuntu 22.04 或 24.04
- RISC-V 交叉编译器：`riscv64-linux-gnu-gcc`
- QEMU RISC-V：`qemu-system-riscv64`
- `make`、`git`、Python 3

安装常用依赖：

```bash
sudo apt update
sudo apt install -y build-essential git python3 qemu-system-misc gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu
```

## 构建与验证

每次切换实验前先清理构建产物。以下以 lazy lab 为例：

```bash
make clean
make LAB=lazy
make LAB=lazy qemu
```

执行对应实验的官方本地评分：

```bash
make clean
make LAB=lazy grade
```

可用实验标识为：`util`、`syscall`、`pgtbl`、`traps`、`lazy`、`cow`、`thread`、`lock`、`fs`、`mmap`、`net`。

> 部分官方压力测试（例如整套 `usertests`、`kalloctest`、`bcachetest` 与 `bigfile`）在低核数 x86 云主机上会因 QEMU 对 RISC-V 的软件模拟触发评分器固定超时；这不应通过修改评分脚本规避。建议使用至少 4 核的高性能 CPU 进行完整长测。

## 上游与许可

本项目基于 [MIT PDOS xv6-labs-2020](https://pdos.csail.mit.edu/6.828/2020/xv6.html)。原始 xv6 代码的版权与许可信息见 [LICENSE](LICENSE)；本仓库新增的实验实现和报告用于课程学习与提交。

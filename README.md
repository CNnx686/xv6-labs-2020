# xv6 Labs 2020 课程项目（中文导航）

本仓库完成 MIT 6.S081 / 6.828（2020）RISC-V xv6 的 11 个基础实验。代码、中文报告与官方验证入口均可追溯，面向课程答辩阅读和现场演示。

## 快速入口

| 你想做什么 | 从这里进入 |
| --- | --- |
| 按 Lab 查找代码、方案和评分命令 | [solutions/README.md](solutions/README.md) |
| 阅读十一份完整中文实验报告 | [reports/README.md](reports/README.md) |
| 查看中文环境说明、运行方法和全部索引 | [README_CN.md](README_CN.md) |
| 查看内核实现 | [kernel/](kernel/) |
| 查看用户态程序 | [user/](user/) |

## 现场运行

```bash
make clean
make LAB=util grade
```

将 `util` 替换为 `syscall`、`pgtbl`、`traps`、`lazy`、`cow`、`thread`、`lock`、`fs`、`mmap` 或 `net`，即可运行对应实验的 MIT 官方评分。

答辩应以现场终端结果为准：评分脚本、测试程序和时限均未修改；不以截图或录屏替代运行。

## 重要说明

根目录中无扩展名的 [`README`](README) 是 xv6 上游文件，并被 System calls 官方评分作为输入。为保持评分可复现性，该文件保留原样；中文说明集中在本文件与 [README_CN.md](README_CN.md)。

本项目基于 [MIT PDOS xv6-labs-2020](https://pdos.csail.mit.edu/6.828/2020/xv6.html)，原始 xv6 许可见 [LICENSE](LICENSE)。

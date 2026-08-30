# xv6 实验报告索引

以下报告均以中文撰写，按实验目标、设计、实现、验证、结果分析与总结组织。若要在答辩中定位源码和运行命令，请先阅读 [solutions/](../solutions/README.md)；报告中的命令和测试结论应以对应提交中的源码和实际运行记录为准。

| 实验 | 报告 | 主要内容 |
| --- | --- | --- |
| Utilities | [utilities-report.md](utilities-report.md) | `sleep`、`pingpong`、`primes`、`find`、`xargs` |
| System calls | [system-calls-report.md](system-calls-report.md) | `trace`、`sysinfo` 与系统调用链路 |
| Page tables | [page-tables-report.md](page-tables-report.md) | 页表打印、用户态访问优化、统计设备 |
| Traps | [traps-report.md](traps-report.md) | 回溯与用户态定时告警 |
| Lazy page allocation | [lazy-page-allocation-report.md](lazy-page-allocation-report.md) | 延迟分配、缺页异常和资源释放 |
| Copy-on-write fork | [copy-on-write-fork-report.md](copy-on-write-fork-report.md) | COW 标记、引用计数与写异常处理 |
| Multithreading | [multithreading-report.md](multithreading-report.md) | 用户线程、上下文切换与屏障 |
| Locks | [lock-report.md](lock-report.md) | 每 CPU 分配器和缓冲区缓存锁优化 |
| File system | [filesystem-report.md](filesystem-report.md) | 大文件、符号链接与文件系统验证 |
| Mmap | [mmap-report.md](mmap-report.md) | 虚拟内存区域、缺页加载和解除映射 |
| Network | [network-report.md](network-report.md) | E1000 驱动收发路径与网络测试 |

## 阅读建议

1. 先阅读目标实验报告的“实验目的”和“总体设计”，再查看源码。
2. 复现时按报告中的命令执行，并使用对应 `LAB` 标识构建。
3. 长时间压力测试应在性能足够的 CPU 主机上运行；不要修改 MIT 评分脚本的时限或判定逻辑。
4. 答辩演示优先在干净工作区执行 `make clean && make LAB=<lab> grade`，不要将截图或录屏作为功能结果的替代品。

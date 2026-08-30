# Multithreading：用户级线程与同步

## 运行

```bash
make clean && make LAB=thread grade
```

## 代码与方案

- [user/uthread.c](../../user/uthread.c)：初始化线程栈与上下文，在调度器中选择并切换可运行线程。
- [user/uthread_switch.S](../../user/uthread_switch.S)：保存/恢复 RISC-V 被调用者保存寄存器。
- [notxv6/ph.c](../../notxv6/ph.c)、[notxv6/barrier.c](../../notxv6/barrier.c)：完成哈希表并发、互斥锁和可复用屏障。
- [answers-thread.txt](../../answers-thread.txt)：记录同桶表头覆盖导致丢键的竞态交错。

重点是线程状态转换、上下文保存完整性，以及用轮次编号避免屏障跨轮误放行。详见[实验报告](../../reports/multithreading-report.md)。

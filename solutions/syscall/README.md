# System calls：系统调用扩展

## 运行

```bash
make clean && make LAB=syscall grade
```

## 代码与方案

- [user/user.h](../../user/user.h)、[user/usys.pl](../../user/usys.pl)：声明并生成 `trace`、`sysinfo` 的用户态跳板。
- [kernel/syscall.h](../../kernel/syscall.h)、[kernel/syscall.c](../../kernel/syscall.c)：分配编号、分派处理函数和维护调用名表。
- [kernel/proc.h](../../kernel/proc.h)、[kernel/proc.c](../../kernel/proc.c)：保存并在 `fork` 时继承追踪掩码，提供进程计数。
- [kernel/sysproc.c](../../kernel/sysproc.c)、[kernel/kalloc.c](../../kernel/kalloc.c)：实现参数读取、用户地址复制、空闲内存和进程数统计。

设计重点是用户 ABI、内核参数校验和 `copyout` 失败路径。详见[实验报告](../../reports/system-calls-report.md)。

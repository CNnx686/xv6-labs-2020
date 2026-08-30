# Mmap：文件映射与 VMA 生命周期

## 运行

```bash
make clean && make LAB=mmap grade
```

## 代码与方案

- [kernel/proc.h](../../kernel/proc.h)：定义 VMA，保存映射地址、长度、保护位、共享属性和文件引用。
- [kernel/syscall.h](../../kernel/syscall.h)、[kernel/syscall.c](../../kernel/syscall.c)、[kernel/sysfile.c](../../kernel/sysfile.c)：`mmap`/`munmap` ABI、参数校验和 VMA 登记。
- [kernel/proc.c](../../kernel/proc.c)：按需载入文件页、解除映射、写回以及 `fork`/`exit` 的 VMA 生命周期。
- [kernel/trap.c](../../kernel/trap.c)：把用户读写页故障分派给映射缺页处理。
- [kernel/defs.h](../../kernel/defs.h)：导出 VMA 辅助函数。

VMA 是映射的逻辑描述，PTE 是已兑现页面；缩小或取消映射时两者、文件偏移与脏页写回必须保持一致。详见[实验报告](../../reports/mmap-report.md)。

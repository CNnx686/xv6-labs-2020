# Copy-on-write fork：写时复制

## 运行

```bash
make clean && make LAB=cow grade
```

## 代码与方案

- [kernel/vm.c](../../kernel/vm.c)：`uvmcopy` 将父子页映射为共享只读 COW 页；写异常时建立私有副本并刷新 TLB。
- [kernel/kalloc.c](../../kernel/kalloc.c)：维护物理页引用计数，最后一个引用释放时才归还空闲链表。
- [kernel/trap.c](../../kernel/trap.c)：识别存储页故障并调用 COW 拆分路径。
- [kernel/defs.h](../../kernel/defs.h)：导出 COW 与引用计数辅助接口。

核心不变量是“每个引用数等于仍映射该物理页的用户 PTE 数”，拆分或解除映射时必须成对更新。详见[实验报告](../../reports/copy-on-write-fork-report.md)。

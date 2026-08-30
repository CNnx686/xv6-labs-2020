# Locks：并行性与锁粒度

## 运行

```bash
make clean && make LAB=lock grade
```

## 代码与方案

- [kernel/kalloc.c](../../kernel/kalloc.c)：每 CPU 空闲页链表；本地优先分配，空时从其他 CPU 窃取。
- [kernel/bio.c](../../kernel/bio.c)：17 个哈希桶、桶锁、未命中协调和安全的缓存替换。
- [kernel/buf.h](../../kernel/buf.h)：块缓存桶链表相关字段。

常见路径只获取本 CPU 链表锁或目标桶锁；未命中路径遵守固定锁顺序，以同时保证低竞争、无重复缓存和无死锁。详见[实验报告](../../reports/lock-report.md)。

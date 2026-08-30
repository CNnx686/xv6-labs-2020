# Lazy allocation：延迟页分配

## 运行

```bash
make clean && make LAB=lazy grade
```

## 代码与方案

- [kernel/vm.c](../../kernel/vm.c)：将合法、尚未映射的用户虚拟页按需 `kalloc`、清零和映射。
- [kernel/trap.c](../../kernel/trap.c)：将用户 page fault 路由到延迟分配路径，并在非法访问或分配失败时杀死进程。
- [kernel/proc.c](../../kernel/proc.c)：允许 `sbrk` 仅更新逻辑大小，释放时容忍页表项不存在。
- [kernel/defs.h](../../kernel/defs.h)：声明共享的延迟分配辅助函数。

设计重点是区分“地址位于 `p->sz` 内”与“该页已有有效 PTE”，并让 `copyin/copyout` 等内核访问路径遵循同一规则。详见[实验报告](../../reports/lazy-page-allocation-report.md)。

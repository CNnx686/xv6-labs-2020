# Page tables：页表与每进程内核页表

## 运行

```bash
make clean && make LAB=pgtbl grade
```

## 代码与方案

- [kernel/vm.c](../../kernel/vm.c)：`vmprint`、用户页映射镜像、`copyin_new` 与页表释放。
- [kernel/proc.h](../../kernel/proc.h)、[kernel/proc.c](../../kernel/proc.c)：每进程内核页表及其创建、同步、释放和 SATP 切换。
- [kernel/exec.c](../../kernel/exec.c)：新映像提交时更新内核侧用户映射，失败时恢复旧状态。
- [kernel/virtio_disk.c](../../kernel/virtio_disk.c)：以当前进程内核页表翻译栈上缓冲区。
- [answers-pgtbl.txt](../../answers-pgtbl.txt)：官方思考题答案。

关键不变量是：用户页表和进程内核页表的共享物理页映射必须同步，且内核映射不带 `PTE_U`。详见[实验报告](../../reports/page-tables-report.md)。

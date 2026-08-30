# Traps：回溯与用户态定时告警

## 运行

```bash
make clean && make LAB=traps grade
```

## 代码与方案

- [kernel/trap.c](../../kernel/trap.c)：在用户时钟中断中维护 alarm 周期、保存用户寄存器并跳转处理函数；`sigreturn` 后恢复上下文。
- [kernel/proc.h](../../kernel/proc.h)：保存 alarm 周期、处理函数地址、重入状态和 trapframe 备份。
- [kernel/sysproc.c](../../kernel/sysproc.c)：实现 `sigalarm` 和 `sigreturn`。
- [kernel/printf.c](../../kernel/printf.c)：通过 frame pointer 回溯内核调用链。
- [answers-traps.txt](../../answers-traps.txt)：`call.asm` 对应的官方问答。

关键点是 alarm 不可重入，且返回后必须恢复原用户现场。详见[实验报告](../../reports/traps-report.md)。

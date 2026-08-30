# Utilities：用户态工具程序

## 运行

```bash
make clean && make LAB=util grade
```

## 代码与方案

- [sleep](../../user/sleep.c)：校验 tick 参数后调用现有 `sleep()` 系统调用。
- [pingpong](../../user/pingpong.c)：父子进程通过两条单向管道传递字节，并关闭无用端避免 EOF 被阻塞。
- [primes](../../user/primes.c)：以递归进程管线实现素数筛。
- [find](../../user/find.c)：通过目录项递归遍历匹配文件名。
- [xargs](../../user/xargs.c)：逐行读取标准输入，构造 `exec` 参数并等待子进程。
- [Makefile](../../Makefile)：将五个程序加入 `UPROGS`，写入 xv6 初始文件系统。

详细过程与测试解释见[实验报告](../../reports/utilities-report.md)。

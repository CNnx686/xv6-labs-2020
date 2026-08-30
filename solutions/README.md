# 各 Lab 代码与解决方案导航

本目录不复制一份 xv6 源代码。`kernel/` 与 `user/` 是唯一的实现来源；每个子目录把**实验目标、官方构建命令、实际代码路径、关键设计和对应中文报告**放在一起，便于答辩时快速定位。

统一运行方式：

```bash
make clean
make LAB=<lab> grade
```

评分脚本、测试程序和时限保持 MIT 原样。构建镜像、QEMU 输出和现场服务器日志不纳入 Git；答辩时应在可运行终端现场执行命令，而不是以截图或录屏替代。

| Lab 标识 | 导航 | 主要主题 |
| --- | --- | --- |
| `util` | [Utilities](util/README.md) | 用户程序、管道、目录遍历、`exec` |
| `syscall` | [System calls](syscall/README.md) | `trace`、`sysinfo`、ABI |
| `pgtbl` | [Page tables](pgtbl/README.md) | 页表、内核映射、`copyin` |
| `traps` | [Traps](traps/README.md) | 回溯、用户态 alarm |
| `lazy` | [Lazy allocation](lazy/README.md) | 缺页分配与地址检查 |
| `cow` | [Copy-on-write](cow/README.md) | 引用计数与写时复制 |
| `thread` | [Multithreading](thread/README.md) | 用户线程与屏障 |
| `lock` | [Locks](lock/README.md) | 每 CPU 分配器与块缓存分桶 |
| `fs` | [File system](fs/README.md) | 二级间接块与符号链接 |
| `mmap` | [Mmap](mmap/README.md) | VMA、缺页、写回 |
| `net` | [Network](net/README.md) | E1000 收发与 socket |

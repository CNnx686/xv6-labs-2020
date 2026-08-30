# File system：大文件与符号链接

## 运行

```bash
make clean && make LAB=fs grade
```

## 代码与方案

- [kernel/fs.h](../../kernel/fs.h)、[kernel/file.h](../../kernel/file.h)：扩展 inode 地址布局与最大文件规模。
- [kernel/fs.c](../../kernel/fs.c)：二级间接块的分配、寻址与递归释放。
- [kernel/stat.h](../../kernel/stat.h)、[kernel/fcntl.h](../../kernel/fcntl.h)：`T_SYMLINK` 与 `O_NOFOLLOW`。
- [kernel/syscall.h](../../kernel/syscall.h)、[kernel/syscall.c](../../kernel/syscall.c)、[kernel/sysfile.c](../../kernel/sysfile.c)：`symlink` ABI 和 `open` 的链接解析。
- [user/user.h](../../user/user.h)、[user/usys.pl](../../user/usys.pl)：用户态系统调用包装。

设计重点是二级索引边界、每一级分配失败的回收，以及符号链接循环的有限深度检测。详见[实验报告](../../reports/filesystem-report.md)。

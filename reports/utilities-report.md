# xv6 Utilities 实验报告

## 1. 实验概述

本实验基于 MIT 6.S081 2020 的 `xv6-labs-2020` 的 `util` 分支，目标是通过
编写用户态程序熟悉 xv6 的系统调用、父子进程、管道、目录遍历、文件描述符和
`exec` 接口。

## 2. 实验环境

- Windows WSL2：Ubuntu 24.04
- xv6 目录：`/home/cnnx686/xv6-labs-2020`
- 模拟器：QEMU 8.2.2
- 交叉编译器：riscv64-linux-gnu-gcc 13.3.0
- Git 分支：`solution-util`
- GitHub 仓库：已创建，首次推送与远端验证将在全部实验完成后进行。

图 1 展示了本机 QEMU 成功启动 xv6 并在 shell 中执行 `ls` 的环境验证画面。

![图 1：xv6 启动与 shell 验证](assets/utilities/01-xv6-boot.png)

## 3. 完成情况

| 功能 | 源文件 | focused grader | 手动验证 | 状态 |
| --- | --- | --- | --- | --- |
| sleep | `user/sleep.c` | 通过 | 通过 | 已完成 |
| pingpong | `user/pingpong.c` | 通过 | 通过 | 已完成 |
| primes | `user/primes.c` | 通过 | 通过 | 已完成 |
| find | `user/find.c` | 通过 | 通过 | 已完成 |
| xargs | `user/xargs.c` | 通过 | 通过 | 已完成 |

## 4. sleep

### 4.1 目标

实现用户态命令 `sleep ticks`。程序将命令行字符串参数转换为整数，并调用 xv6
已有的 `sleep` 系统调用暂停相应 tick 数；缺少参数时输出用法提示。

### 4.2 实现说明

程序位于 `user/sleep.c`。当 `argc != 2` 时，程序向标准错误输出
`Usage: sleep ticks` 并以状态码 1 退出；否则调用 `sleep(atoi(argv[1]))`，
随后以 `exit(0)` 正常结束。`Makefile` 中的 `$U/_sleep\\` 使该程序被写入
xv6 的初始文件系统。

### 4.3 测试结果

执行 `./grade-lab-util sleep` 后，`sleep, no arguments`、`sleep, returns`
和 `sleep, makes syscall` 三项均通过。实际 xv6 shell 验证如下：

```text
$ sleep
Usage: sleep ticks
$ sleep 10
$
```

### 4.4 问题与收获

该功能无需修改内核：内核已经提供 `sys_sleep`，用户程序的职责是校验参数、
调用用户态系统调用接口并正确退出。这说明用户态的函数声明与系统调用桩共同
构成了访问内核服务的边界。

## 5. pingpong

### 5.1 目标

通过两条方向相反的管道，让父进程向子进程发送一个字节，再由子进程回传一个
字节。子进程输出 `received ping`，父进程输出 `received pong`。

### 5.2 实现说明

`user/pingpong.c` 创建 `p2c` 和 `c2p` 两个管道后调用 `fork`。子进程关闭
不需要的两个描述符，从 `p2c` 读取一个字节、输出自己的 PID 和 ping 信息，
再通过 `c2p` 回写该字节。父进程关闭相反方向的描述符，写入、读取并输出 pong
信息，最后使用 `wait(0)` 回收子进程。及时关闭无用端避免了管道引用残留。

### 5.3 测试结果

`./grade-lab-util pingpong` 通过。实际 xv6 shell 输出如下；PID 会随运行变化：

```text
$ pingpong
4: received ping
3: received pong
$
```

### 5.4 问题与收获

两个进程继承了所有管道描述符，因此仅创建管道不足以形成正确的通信方向；每个
进程都必须关闭自己不用的一端。父进程在收到回传字节后再 `wait`，既保证通信
完成，也避免留下僵尸进程。

## 6. primes

### 6.1 目标

使用管道实现并发埃氏筛。第一个进程把 2 到 35 依次写入管道；每发现一个素数，
就创建一个新的筛选进程，将其倍数过滤后把剩余整数传给下一阶段。

### 6.2 实现说明

`user/primes.c` 中的 `sieve` 每次先从左侧管道读出第一个整数并将其作为当前
素数输出，然后创建右侧管道和子进程。父进程只把不能被当前素数整除的整数写到
右侧；子进程递归执行下一阶段。写端关闭后，`read` 返回 0，最末阶段退出；每个
阶段调用 `wait(0)`，使最初的进程在整条管线结束后才退出。

### 6.3 测试结果

`./grade-lab-util primes` 通过。实际 xv6 shell 输出如下：

```text
$ primes
prime 2
prime 3
prime 5
prime 7
prime 11
prime 13
prime 17
prime 19
prime 23
prime 29
prime 31
$
```

### 6.4 问题与收获

管线中的每个阶段都必须关闭不再需要的描述符。若某个写端被意外保留，右侧读端
就不会收到 EOF，后续进程可能永久等待。使用二进制 `int` 传递数据也避免了将
整数格式化为字符串再解析的额外复杂度。

## 7. find

### 7.1 目标

实现简化版 UNIX `find`：在给定目录树中递归查找名称等于指定字符串的文件，并
输出其完整相对路径。

### 7.2 实现说明

`user/find.c` 通过 `open` 和 `fstat` 判断路径类型。对于目录，程序逐个读取
固定长度的 `struct dirent`，复制 `de.name` 到以 NUL 结尾的路径缓冲区，并递归
调用自身。使用 `strcmp` 比较名称；明确跳过 `.` 和 `..`，避免递归重新进入当前
目录或父目录。对于每个已打开的文件描述符，函数在返回前调用 `close`。

### 7.3 测试结果

`./grade-lab-util find` 的当前目录和递归两项均通过。实际 xv6 shell 验证如下：

```text
$ echo > b
$ mkdir a
$ echo > a/b
$ find . b
./b
./a/b
$
```

### 7.4 问题与收获

xv6 的目录项名称长度固定为 `DIRSIZ`，不能直接假定它是普通 C 字符串；因此
必须复制到缓冲区并补充结尾的 `0`。同时，字符串内容比较必须使用 `strcmp`，
`==` 只比较指针地址，不能判断名称是否相同。

## 8. xargs

### 8.1 目标

实现简化版 UNIX `xargs`：从标准输入逐行读取数据，并为每一行创建子进程执行
指定命令；原命令参数保留在前，输入行中的空格或制表符分隔单词追加在后。

### 8.2 实现说明

`user/xargs.c` 每次只读取一个字符，以换行符作为一条输入记录的边界。`run` 先
把 `argv[1]` 到末尾的原始命令参数复制到 `MAXARG` 限制内的参数数组，再原地将
当前输入行按空格和制表符切分为 NUL 结尾的单词。子进程调用 `exec`，父进程用
`wait(0)` 等待该命令结束后才处理下一行。

### 8.3 测试结果

`./grade-lab-util xargs` 通过。重新生成干净文件系统后，在 xv6 中执行
`sh < xargstest.sh`，得到三行 `hello`：

```text
$ sh < xargstest.sh
$ $ $ $ $ $ hello
hello
hello
$ $
```

其中多余的 `$` 是 xv6 shell 处理脚本输入时的正常提示符行为。

### 8.4 问题与收获

`exec` 的参数数组必须以空指针结束，且其中的字符串地址在子进程执行前必须
仍然有效。该实现满足本实验“每行执行一次”的要求；复杂的引号语义与多行批量
优化不属于官方基础要求。

## 9. 总体测试结果

在写入真实的 `time.txt`（8 小时）后，执行 `make grade` 的实际结果为
`Score: 100/100`。其中 `sleep`、`pingpong`、`primes`、两个 `find` 测试、
`xargs` 和 `time` 均通过。

## 10. 实验总结

本实验从简单的系统调用封装开始，逐步使用了父子进程、双向管道、递归进程管线、
递归目录遍历和 `exec` 参数构造。实验中最重要的实践是：关闭不需要的文件描述符，
等待子进程结束，正确处理固定长度目录项，以及让参数数组以空指针结束。每个功能
均先运行官方 focused grader 获得缺失程序的失败基线，再完成最小实现并重新验证。

## 11. 提交检查清单

- 五个 focused grader 均通过。
- `make grade` 获得 100/100。
- `time.txt` 记录真实投入时间 8 小时。
- 所有测试结论均来自本机实际命令输出。
- GitHub 链接将在首次成功推送并验证远端后填写。

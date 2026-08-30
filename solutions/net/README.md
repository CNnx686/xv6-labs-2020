# Network：E1000 驱动与 socket

## 运行

```bash
make clean && make LAB=net grade
```

## 代码与方案

- [kernel/e1000.c](../../kernel/e1000.c)：发送/接收描述符环、DMA 地址、mbuf 所有权和中断确认。
- [kernel/net.c](../../kernel/net.c)、[kernel/sysnet.c](../../kernel/sysnet.c)：以太网、ARP/IP/UDP/DNS 与 socket 系统调用路径。
- [kernel/net.h](../../kernel/net.h)：网络缓冲区、协议头和网络接口定义。
- [kernel/start.c](../../kernel/start.c)、[Makefile](../../Makefile)：当前 QEMU/GCC 环境的兼容配置。

发送描述符先写完内容再推进 TDT；接收路径先补充替代 mbuf、归还 RDT，再在锁外交给协议栈，避免 ARP 回包重入同一锁。详见[实验报告](../../reports/network-report.md)。

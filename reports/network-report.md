# xv6 network（网络驱动）实验报告

## 1. 实验信息与依据

| 项目 | 内容 |
| --- | --- |
| 课程与实验 | MIT 6.S081 / 6.828 2020，Lab: network |
| 姓名 | 陈南 |
| 起始基线 | 官方 origin/net，提交 8c336ca |
| 实现分支 | solution-net |
| 开发环境 | Windows + WSL2 + Ubuntu 24.04 |
| 模拟器与工具链 | QEMU 8.2.2；riscv64-linux-gnu-gcc 13.3.0 |
| 源码仓库 | <https://github.com/CNnx686/xv6-labs-2020> |
| 官方实验说明 | <https://pdos.csail.mit.edu/6.828/2020/labs/net.html> |
| 实际投入时间 | 15 小时；根目录 time.txt 的唯一内容为 15 |

本报告依据课程项目要求、MIT 官方 network 实验说明、未改动的 grade-lab-net、当前代码差异和实际终端输出编写。报告借鉴既有实验报告的组织方式，但没有复制其他仓库的文字或实现。

## 2. 实验目标、范围与评分

目标是补全 xv6 的 Intel E1000 网卡驱动发送和接收路径，使已有的 ARP、IPv4、UDP 与 DNS 协议栈经 QEMU user-mode 网络与宿主机通信。严格按照官方基础要求，唯一功能改动在 kernel/e1000.c 的两个函数：e1000_transmit() 与 e1000_recv()。

发送函数把完整以太网帧提交给 TX 描述符环，并在硬件完成后回收旧 mbuf。接收函数在 E1000 中断后回收所有完成的 RX 描述符，把帧交给既有 net_rx()，再为每个描述符补入新的 DMA 缓冲区。没有实现官方 optional challenges，例如更改 MAC、额外协议、IP 分片或接收性能优化。

grade-lab-net 的分值为：ping 40 分、单进程 100 次 ping 20 分、10 个子进程并发 ping 20 分、DNS 19 分、time.txt 1 分，共 100 分。

## 3. 组件边界与数据流

用户态 user/nettests.c 通过 connect()、write()、read() 发起 UDP 请求。kernel/sysnet.c 与 kernel/net.c 已负责将数据封装为 UDP、IP、以太网帧；本实验只在发送端将 mbuf 交给 E1000，在接收端把 E1000 的 mbuf 交回 net_rx()。

```text
nettests
  → connect/write/read
  → sysnet.c / net.c（UDP → IP → Ethernet）
  → e1000_transmit（TX 描述符环 → QEMU e1000）
  → QEMU user-mode 网络 / 宿主 UDP echo 或公网 DNS
  → E1000 RX 中断 → e1000_recv（RX 描述符环）
  → net_rx（Ethernet → IP/ARP → UDP → socket 接收队列）
  → read 返回给 nettests
```

Makefile 的 LAB=net 分支通过 -device e1000 和 -netdev user 建立网卡与 NAT，并转发宿主 UDP 端口。grade-lab-net 会自行启动 make server，再启动携带 nettests 的 QEMU，所以 make grade 是端到端测试。

## 4. 描述符环与所有权

初始化代码创建长度均为 16 的 tx_ring[] 和 rx_ring[]，描述符 addr 指向可被网卡 DMA 访问的 mbuf 数据区。

| 路径 | 可复用条件 | 提交给硬件 | 完成信号 | 回收方式 |
| --- | --- | --- | --- | --- |
| TX | 当前槽的 DD 已置位 | 写 addr、length、EOP 和 RS，清 status，推进 TDT | 硬件回写 DD | 下次复用该槽前释放 tx_mbufs[index] |
| RX | 驱动持有新的空 mbuf | 写 addr、清 status，推进 RDT | 硬件写入 length 并置 DD | 旧 mbuf 转交 net_rx()，槽换入新 mbuf |

TX 的 mbuf 在 transmit 返回时不能释放，因为硬件仍可能 DMA 读取它。因此 tx_mbufs[] 保留指针直到相同描述符再获 DD。RX 的旧 mbuf 转移给协议栈后可能被释放或排入 socket 队列，驱动不能再使用。

## 5. 实现说明

### 5.1 e1000_transmit()

函数先取得 e1000_lock，读取 E1000_TDT 指向的槽。如果状态中没有 E1000_TXD_STAT_DD，说明硬件仍拥有前一帧，释放锁并返回 -1；已有 net_tx_eth() 会释放这次未提交的 mbuf。

可用时先释放 tx_mbufs[index] 中已完成的旧帧，再按顺序填写 m->head 的 DMA 地址、m->len、E1000_TXD_CMD_EOP | E1000_TXD_CMD_RS、status=0，并保存新 mbuf 指针。最后将 (index + 1) % TX_RING_SIZE 写入 TDT 作为设备门铃。所有描述符数据完成后才释放锁。

### 5.2 e1000_recv()

接收从 (RDT + 1) % RX_RING_SIZE 起扫描，因为 RDT 是驱动已经还给网卡的最后一个位置。只要当前描述符的 E1000_RXD_STAT_DD 已置位，就执行以下步骤：

1. 保存旧 rx_mbufs[index]，把描述符的实际 length 写入 m->len。
2. 分配 mbufalloc(0) 作为替代缓冲区；失败时 panic("e1000")，绝不向网卡提供空 DMA 地址。
3. 将替代 mbuf 写入软件数组及描述符 addr，清除 status，并把当前 index 写入 RDT 归还设备。
4. 释放 e1000_lock，调用 net_rx(m)，重新加锁后继续扫描下一项。

锁外调用 net_rx() 是关键并发细节。ARP 请求会经 net_rx() 调用 net_tx_arp()，最终重入 e1000_transmit() 并申请同一把 e1000_lock；若在锁内交付 mbuf，会发生自锁死锁。先替换描述符并推进 RDT，再在锁外进入协议栈，既维护环一致性，也允许 ARP 应答正常发出。

### 5.3 中断与同步

e1000_intr() 先向 E1000_ICR 写入 0xffffffff 确认中断，再调用接收路径。TX 系统调用路径和 RX 中断路径都借 e1000_lock 保护描述符与 mbuf 关联；RX 只在已完成一项描述符的归还后暂时放锁，避免协议栈重入死锁。

## 6. 红绿测试与实际结果

官方 origin/net 基线最初在 GCC 13 上被 user/sh.c 的无限递归诊断和 -Werror 阻断。Makefile 因此加入受编译器探测保护的 -Wno-error=infinite-recursion：仅放宽这项旧教学代码告警，其他告警仍为错误。

之后虽然内核能链接，QEMU 8.2.2 中却没有 xv6 输出，评分脚本只能等待超时。经实际验证，在 start() 的 mret 前设置一个 NAPOT PMP R|W|X 项以允许 supervisor mode 访问 xv6 假定可用的物理地址后，系统正常启动。这是本机 QEMU 兼容项，不修改网络算法、测试脚本或任何时限。

空驱动时，原样 make grade 已实际进入 xv6：

```text
hart 1 starting
init: starting sh
$ nettests
nettests running on port 26099
testing ping:
```

随后约 38 秒超时，证明网络红灯来自等待回包。仅完成 TX 环后仍停在第一项 ping；完成 RX 环后，四项网络功能全部通过。

最终在 solution-net 中执行未加参数的 make grade，实际尾部为：

```text
== Test running nettests ==
$ make qemu-gdb
(9.5s)
== Test   nettest: ping ==
  nettest: ping: OK
== Test   nettest: single process ==
  nettest: single process: OK
== Test   nettest: multi-process ==
  nettest: multi-process: OK
== Test   nettest: DNS ==
  nettest: DNS: OK
== Test time ==
time: OK
Score: 100/100
```

四项网络功能及时间项均为实测通过。time.txt 只包含用户确认的实际投入时间 15，因此该项没有依赖伪造的时间数据。

## 7. 评分脚本与质量检查

交付前实际执行：

```sh
git diff --exit-code -- grade-lab-net gradelib.py user/nettests.c server.py
git diff --check
```

两条命令均成功且无输出，说明没有改动官方评分框架、网络测试程序或 echo 服务，补丁也没有空白错误。QEMU 运行中生成的 packets.pcap 已恢复为基线版本，未纳入提交。

实际有意义的变更只有：kernel/e1000.c 的官方 TX/RX 实现、Makefile 的 GCC 13 兼容、kernel/start.c 的 QEMU 8.2.2 PMP 兼容、可追溯执行计划和本报告。

## 8. 结论与复现

实现严格维护了 E1000 描述符、mbuf 与硬件寄存器的所有权，因此能够完成 ARP 应答、UDP echo 和 DNS 查询，并通过单进程连续与多进程并发请求。复现命令如下：

```sh
cd /home/cnnx686/xv6-labs-2020/.worktrees/solution-net
make grade
```

本次已写入用户确认的 15 小时并复验，网络四项和时间项均通过，得到完整 100/100 记录。

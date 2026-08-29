# xv6 network Lab Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use `test-driven-development` to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 完成 MIT 6.S081 / 6.828 2020 network 实验的官方基础要求：实现 E1000 的发送与接收描述符环，使未修改的 `grade-lab-net` 通过。

**Architecture:** `e1000_transmit()` 在 `TDT` 指向的空闲发送描述符中登记 mbuf 的 DMA 缓冲区地址、长度和命令位，并在硬件完成后释放旧 mbuf；中断路径的 `e1000_recv()` 从 `(RDT + 1) % RX_RING_SIZE` 开始回收所有 DD 已置位的接收描述符，将收到的 mbuf 交给既有网络栈，再配置新的 mbuf 并推进 `RDT`。驱动共享状态由已有的 `e1000_lock` 保护。

**Tech Stack:** xv6-riscv C、QEMU 的 e1000 PCI 设备、RISC-V 中断、QEMU user-mode 网络、官方 `nettests`、`grade-lab-net`。

---

## 已确认的边界

- 官方任务只修改 `kernel/e1000.c` 中的 `e1000_transmit()` 与 `e1000_recv()`；`kernel/net.c` 已提供 ARP、IP、UDP、DNS 处理与 `net_rx()`。
- 使用已有 16 项 TX/RX 描述符环、`tx_mbufs[]`、`rx_mbufs[]`、`e1000_lock` 和 E1000 寄存器/标志常量；不改变设备初始化与网络协议栈。
- TX 描述符必须设置 `E1000_TXD_CMD_EOP | E1000_TXD_CMD_RS`，并以 `E1000_TXD_STAT_DD` 判断硬件是否完成；满环时返回 `-1`，调用者负责释放传入 mbuf。
- RX 只处理完整描述符（DD 位），把实际 `length` 写入 mbuf，调用 `net_rx()` 转交所有权，随后立即补入一个新的 `mbufalloc(0)` 缓冲区并清除状态，最后推进 RDT。
- 不实现官方 optional challenges（RX 描述符批处理优化、修改网卡 MAC、IP fragmentation、TCP 或额外网络协议）。
- 不编辑 `grade-lab-net`、`gradelib.py`、`user/nettests.c`、`server.py` 或 QEMU 的时间阈值。
- `time.txt` 仅在用户提供本次实际投入时长后写入；报告只记录实际出现的命令和输出。

## Task 1: 确立基线与消除工具链阻断

**Files:**
- Modify: `Makefile`（仅 GCC 13 兼容诊断）
- Modify: `kernel/start.c`（仅 QEMU 8.2 PMP 兼容初始化）
- Test: `make grade`

- [x] **Step 1: 在官方 `origin/net` 基线运行原样评分脚本。**

  Run: `make grade`

  Expected: 当前 Ubuntu 24.04 的 RISC-V GCC 13 将 `user/sh.c` 的教学代码识别为 `-Winfinite-recursion`，而 `-Werror` 将其升级为构建错误；此时尚未进入网络测试。

- [x] **Step 2: 添加受编译器探测保护的单一兼容选项。**

  在 `CFLAGS = ...` 后加入：

  ```make
  CFLAGS += $(shell $(CC) -Wno-error=infinite-recursion -E -x c /dev/null >/dev/null 2>&1 && echo -Wno-error=infinite-recursion)
  ```

  该选项只在编译器支持时禁用这一个历史教学代码告警的 `-Werror` 升级，保留其他 `-Werror`；不改变内核、网络语义、官方测试或超时。

- [x] **Step 3: 为 QEMU 8.2 设置最小机器态 PMP 放行。**

  已观测到内核虽已链接却不能启动、评分脚本只能等待 QEMU 超时。这是新版 QEMU 默认执行的 supervisor-mode PMP 访问检查所致。在 `start()` 执行 `mret` 前，以 NAPOT 的 `R|W|X` PMP 项覆盖全部物理内存；它只允许 xv6 原本假设可访问的物理地址范围，不涉及 E1000 描述符算法或评分程序。

- [x] **Step 4: 重新运行原样评分，得到真正的网络红灯。**

  Run: `make grade`

  Expected: 内核可构建和启动，`nettests` 至少在 `testing ping:` 阶段失败或超时，证明空实现的 E1000 收发路径不能绕过测试。

## Task 2: 实现发送环 `e1000_transmit()`

**Files:**
- Modify: `kernel/e1000.c`
- Test: `make grade`（重点观察首个 ping）

- [x] **Step 1: 保持 Task 1 的网络红灯。**

  Expected: `nettests` 无法得到宿主 UDP echo 的应答；这验证发送路径尚未可用。

- [x] **Step 2: 在持有 `e1000_lock` 的条件下检查当前 `regs[E1000_TDT]`。**

  若 `tx_ring[index].status` 没有 `E1000_TXD_STAT_DD`，立即释放锁并返回 `-1`，不覆盖仍归硬件所有的描述符。

- [x] **Step 3: 回收该槽此前完成发送的 mbuf，并提交新描述符。**

  若 `tx_mbufs[index]` 非空，调用 `mbuffree()`；然后设置 `addr=(uint64)m->head`、`length=m->len`、`cmd=EOP|RS`、`status=0`，并把 `m` 保存到 `tx_mbufs[index]`，使 DMA 期间缓冲区不会被释放。

- [x] **Step 4: 推进 TDT 并验证发送路径。**

  写入 `(index + 1) % TX_RING_SIZE` 到 `E1000_TDT` 后释放锁、返回 0。运行 `make grade`。

  Expected: 发送出的 ARP/UDP 帧可抵达 QEMU user-mode 网络，但由于接收环仍未处理，ping 仍会失败或超时；这将作为接收实现前的红灯。

## Task 3: 实现接收环 `e1000_recv()`

**Files:**
- Modify: `kernel/e1000.c`
- Test: `make grade`, `make server`, `make qemu`

- [x] **Step 1: 从软件已经归还给网卡的 `RDT` 后一个槽开始扫描。**

  `index = (regs[E1000_RDT] + 1) % RX_RING_SIZE`。当 `rx_ring[index].status & E1000_RXD_STAT_DD` 为真时，该描述符已由硬件写回；DD 未置位就停止，不能越过硬件尚未完成的描述符。

- [x] **Step 2: 将完成的 mbuf 交给网络栈。**

  先将 `rx_mbufs[index]->len` 设为描述符实际 `length`，再调用 `net_rx(rx_mbufs[index])`。该调用接管旧 mbuf 的所有权，可能在协议栈中释放它，也可能由 socket 接收队列保存它。

- [x] **Step 3: 为同一描述符补充新 DMA 缓冲区并归还给设备。**

  分配 `mbufalloc(0)`；若分配失败按 xv6 驱动初始化的既有策略 `panic("e1000")`，避免把空地址交给 DMA。将新 mbuf 保存到 `rx_mbufs[index]`，把它的 `head` 写入 `addr`，清除描述符 `status`，再将该索引写入 `E1000_RDT`。

- [x] **Step 4: 循环处理所有连续完成项并用锁保护共享环。**

  `e1000_intr()` 在确认中断原因后获取 `e1000_lock`，调用接收函数并释放锁；发送路径在自己的函数内使用同一把锁。这样多个 CPU 的系统调用发送与中断接收不会并发修改环状态。

- [x] **Step 5: 先做可观察的人工端到端验证。**

  Terminal A: `make server`；Terminal B: `make qemu`，在 xv6 shell 运行 `nettests`，以 `Ctrl-a` 后按 `x` 退出 QEMU；随后结束 server。Expected: ping、100 次单进程 ping、10 个子进程 ping 和 DNS 都输出 OK。

## Task 4: 官方全量验证与回归检查

**Files:**
- Test: `grade-lab-net`, `gradelib.py`, `kernel/e1000.c`

- [x] **Step 1: 确认评分和测试文件没有改动。**

  Run: `git diff --exit-code -- grade-lab-net gradelib.py user/nettests.c server.py`

  Expected: 成功且无输出。

- [x] **Step 2: 执行未加参数的完整官方评分。**

  Run: `make grade`

  Expected: `nettest: ping`、`single process`、`multi-process`、`DNS`、`time` 均通过，最终 `Score: 100/100`。若公网 DNS 受外部网络策略影响，只记录实际输出并进一步检查 QEMU 的 user 网络，不调高超时或改评分脚本。

- [x] **Step 3: 执行静态与差异检查。**

  Run: `git diff --check`、`git diff -- kernel/e1000.c Makefile`、`git status --short`。

  Expected: 无空白错误；变更只包含 E1000 实现、必要 GCC 兼容项和后续报告/时间记录。

## Task 5: 详细中文报告与交付前审查

**Files:**
- Create: `reports/network-report.md`
- Create: `time.txt`（等待用户确认实际小时数）
- Modify: `docs/superpowers/plans/2026-08-29-network-lab.md`（勾选实际完成项）

- [x] **Step 1: 使用 `lab-report-writer` 组织中文报告。**

  写明实验背景、官方范围、E1000 TX/RX 描述符环的所有权变化、锁与中断关系、ARP/UDP/DNS 的端到端数据流、实际红绿测试结果、环境与兼容项、非功能范围、原样评分结果及可复现命令。引用 MIT 官方说明和当前仓库；不复制参考仓库文字，不编造截图、时长或输出。

- [x] **Step 2: 根据用户给出的实际时长写入 `time.txt`。**

  `time.txt` 只保留一个十进制小时数，使官方 1 分时间检查符合要求。

- [ ] **Step 3: 提交前执行代码与报告审查。**

  检查系统不会提交构建产物、凭据、用户服务器信息或评分脚本改动；审阅相对 `origin/net` 的真实 diff，复跑原样 `make grade` 后再提交隔离分支。合并进累计 `lazy` 分支并推送远程仓库仅在用户明确要求时进行。

## 计划自检

- 覆盖了官方基础的 TX（DD、所有权、EOP/RS、TDT、失败返回）与 RX（RDT+1、DD、长度、`net_rx`、替换缓冲区、RDT）全部条件。
- 覆盖了中断确认、并发锁、宿主 echo、单/多进程 UDP、DNS、未修改评分脚本与时间记录。
- 每一段功能都先保留可观察失败，再以最小实现使下一层测试推进；不包含任何 optional challenge 或人为放宽超时的做法。

# Utilities 实验报告重构 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 将 Utilities 的现有 Markdown 报告扩充为一份基于真实证据、可直接提交的中文完整实验报告。

**Architecture:** 仅修改报告正文，不改动 xv6 实现。报告由“全局信息—总体设计—五项功能—综合验收—参考资料”组成；每项功能统一使用目标、关键设计、实际验证和分析四层结构，所有结论回指到当前代码、命令输出或已有截图。

**Tech Stack:** Markdown、Git、MIT 6.S081 2020 `grade-lab-util`、WSL2/QEMU 实测记录。

---

### Task 1: 建立可追溯的报告证据清单

**Files:**
- Modify: `reports/utilities-report.md`
- Reference: `user/sleep.c`, `user/pingpong.c`, `user/primes.c`, `user/find.c`, `user/xargs.c`, `Makefile`, `time.txt`
- Reference: `reports/assets/utilities/01-xv6-boot.png`

- [ ] **Step 1: 核对报告所列的五个程序均在初始文件系统中注册**

Run:

```bash
grep -nE '\$U/_(sleep|pingpong|primes|find|xargs)' Makefile
```

Expected: 输出五个程序名，证明 `make` 会将它们打包进 `fs.img`。

- [ ] **Step 2: 核对真实测试证据和时间记录**

Run:

```bash
cat time.txt
make grade
```

Expected: `time.txt` 为 `8`；评分末行是 `Score: 100/100`。

- [ ] **Step 3: 在报告中固定证据边界**

在“报告说明”中写明只采用：现有启动截图、实际 shell 输出、focused grader 通过记录、
`make grade` 的 100/100 记录。不要增加不存在的性能数据或截图。

- [ ] **Step 4: Commit**

```bash
git add reports/utilities-report.md
git commit -m "docs(util): document report evidence"
```

### Task 2: 重构全局章节与导航

**Files:**
- Modify: `reports/utilities-report.md`

- [ ] **Step 1: 重写开头元数据和实验目的**

写入实验名称、MIT 6.S081 2020 Utilities、仓库地址
`https://github.com/CNnx686/xv6-labs-2020`、环境版本及“仓库已创建，待首次推送”的状态。
明确本报告只覆盖 `sleep`、`pingpong`、`primes`、`find`、`xargs` 五项官方基础任务，
不把可选 `uptime` 挑战写成已完成项目。

- [ ] **Step 2: 增加总体设计与验证矩阵**

加入一张表，列为“任务、关键系统接口/数据结构、核心风险、验证方式”。
表项应分别覆盖：`sleep/atoi`、`pipe+fork+wait`、递归筛法与 EOF、`struct dirent` 与
目录递归、`exec` 的 `argv` 终止符。

- [ ] **Step 3: 规范环境截图的图题和解释**

保留：

```markdown
![图 1：xv6 启动与 shell 验证](assets/utilities/01-xv6-boot.png)
```

图题说明它只证明本机 QEMU 能启动并进入 xv6 shell，不能替代后续各程序的评分结果。

- [ ] **Step 4: Commit**

```bash
git add reports/utilities-report.md
git commit -m "docs(util): restructure report overview"
```

### Task 3: 按统一证据链改写五个功能小节

**Files:**
- Modify: `reports/utilities-report.md`
- Reference: `user/sleep.c`, `user/pingpong.c`, `user/primes.c`, `user/find.c`, `user/xargs.c`

- [ ] **Step 1: 重写 sleep 与 pingpong 小节**

对 `sleep` 写清 `argc != 2`、`atoi`、用户态 `sleep` 接口和三项 focused grader；
对 `pingpong` 写清两条单向管道、父子进程关闭的端点、单字节交换与 `wait(0)`。
保留已经记录的实际 shell 输出，并注明 PID 每次运行可能不同。

- [ ] **Step 2: 重写 primes 与 find 小节**

对 `primes` 写清首个整数作为当前素数、过滤后写入下一级、关闭写端产生 EOF、各级
`wait(0)`；对 `find` 写清 `fstat` 的目录判断、`DIRSIZ` 名称复制后补零、跳过 `.`/`..`
和路径长度上界。仅摘录能说明这些设计的短代码片段。

- [ ] **Step 3: 重写 xargs 小节**

写清逐字符按换行分组、空格和制表符分词、原命令参数在前、`args[n] = 0`
作为 `exec` 参数终止、每行 `fork` 后 `wait(0)`。说明复杂引号解析和跨行批处理不属于本实验基础要求。

- [ ] **Step 4: 对每小节补充“结果分析与易错点”**

每节将实际输出或 focused grader 对应到一项可验证的结论；说明一个与当前实现相关的
错误风险，例如未关闭管道写端会使 `read` 等待 EOF，而不是编造曾发生过的错误。

- [ ] **Step 5: Commit**

```bash
git add reports/utilities-report.md
git commit -m "docs(util): enrich task analyses"
```

### Task 4: 补齐综合验收、引用与静态检查

**Files:**
- Modify: `reports/utilities-report.md`

- [ ] **Step 1: 写入综合验收表与结论**

列出 sleep 的三项、pingpong、primes、find 的两项、xargs、time 共九项通过状态，
并记录实际全量结果 `Score: 100/100` 和真实投入时间 `8` 小时。

- [ ] **Step 2: 补充参考资料与提交检查项**

列出 MIT 官方实验页面、课程项目说明、学长仓库（注明“仅参考结构”）和个人仓库；
检查项写明代码与报告均已提交到本地 Git，远端推送待 GitHub 授权完成后执行。

- [ ] **Step 3: 静态检查报告和仓库状态**

Run:

```bash
git diff --check
test -f reports/assets/utilities/01-xv6-boot.png
grep -n "Score: 100/100" reports/utilities-report.md
git status --short
```

Expected: `git diff --check` 无输出；图片存在；评分文本存在；除本次报告改动外没有非预期文件。

- [ ] **Step 4: Commit**

```bash
git add reports/utilities-report.md
git commit -m "docs(util): finalize Chinese report"
```

# xv6 答辩准备与仓库导航 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 提供一份可在答辩现场直接复现的 xv6 Lab 运行副本，并使 GitHub 仓库能按 Lab 找到代码、方案说明和中文报告。

**Architecture:** 保持 `kernel/` 与 `user/` 为唯一源码；新增 `solutions/` 作为“Lab → 构建命令 → 实际代码路径 → 详细报告”的导航层。服务器从远程 `main` 的干净克隆运行所有官方评分，结果只保留在服务器展示目录，不提交评分输出。

**Tech Stack:** Git、GitHub、WSL2 Ubuntu、QEMU RISC-V、GNU make、MIT xv6-labs-2020 官方评分脚本。

---

### Task 1: 建立答辩服务器运行副本

**Files:**
- Create: `/root/autodl-tmp/xv6-labs-2020-live/defense-run.sh`（服务器临时运行脚本）
- Create: `/root/autodl-tmp/xv6-labs-2020-live/defense-results/*.log`（服务器展示日志，不提交 Git）

- [ ] **Step 1: 从 GitHub main 建立干净克隆**

```bash
git clone --branch main --single-branch https://github.com/CNnx686/xv6-labs-2020.git /root/autodl-tmp/xv6-labs-2020-live
cd /root/autodl-tmp/xv6-labs-2020-live
git status --short
git rev-parse --short HEAD
```

Expected: `git status --short` 无输出，提交为部署时远程 `main` 的 HEAD。

- [ ] **Step 2: 按官方命令逐项运行并保留终端可读日志**

```bash
for lab in util syscall pgtbl traps lazy cow thread lock fs mmap net; do
  make clean
  make LAB="$lab" grade
done
```

Expected: 每个实验使用自己的 `LAB` 宏、原样的 `grade-lab-*` 与 `gradelib.py`；输出中的 `Score:` 行被记录到服务器 `defense-results/summary.tsv`。

- [ ] **Step 3: 现场展示入口**

```bash
cd /root/autodl-tmp/xv6-labs-2020-live
cat defense-results/summary.tsv
screen -r xv6-defense
```

Expected: 可以查看完整汇总，并在测试仍运行时附着到实时终端；不以截图或录屏替代现场演示。

### Task 2: 增加按 Lab 的源码与方案导航

**Files:**
- Create: `solutions/README.md`
- Create: `solutions/<lab>/README.md`（11 个）
- Modify: `README_CN.md`
- Modify: `reports/README.md`

- [ ] **Step 1: 为每个 Lab 记录唯一的构建命令、官方评分命令和真实源码路径**

每个 `solutions/<lab>/README.md` 必须列出 `make clean && make LAB=<lab> grade`，并把实现路径链接到 `kernel/`、`user/`、`Makefile` 和本实验中文报告；不得复制完整 `kernel/` 或提交构建产物。

- [ ] **Step 2: 更新根 README 的答辩阅读路线和环境说明**

```bash
git diff --check -- README_CN.md reports/README.md solutions
```

Expected: 无空白错误；读者可以从根 README 进入报告、方案索引、单项评分命令与现场演示步骤。

### Task 3: 备份与发布前审查

**Files:**
- Create: `D:\xv6-labs-2020答辩材料\代码与报告\`（本地备份）
- Verify: `README_CN.md`、`reports/`、`solutions/`、`kernel/`、`user/`

- [ ] **Step 1: 复制可复现源码与报告到 D 盘**

```powershell
Copy-Item <clean-worktree> D:\xv6-labs-2020答辩材料\代码与报告 -Recurse
```

Expected: 备份含源代码、中文报告、方案导航和 README；不含 `.git`、`.worktrees`、构建镜像和服务器日志。

- [ ] **Step 2: 审查并提交文档导航改动**

```bash
git diff --check
git status --short
git add README_CN.md reports/README.md solutions docs/superpowers/plans/2026-08-30-xv6-defense-preparation.md
git commit -m "docs: organize Chinese lab navigation for defense"
```

Expected: 仅文档与导航改动进入本次提交，实验源代码、官方评分脚本和历史记录保持不变。

- [ ] **Step 3: 推送前单独审计 contributor 诉求**

```bash
git shortlog -sne --all
git log --format='%an <%ae>' github/main | sort -u
```

Expected: 区分“上游 xv6 原始提交作者”和“你自己的新增提交作者”。任何重写公开历史或强制推送动作都必须在展示结果完成后另行确认。

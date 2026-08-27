# xv6 util sleep Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add the required xv6 `sleep` user program, which pauses for a requested number of timer ticks.

**Architecture:** The kernel already implements the `sleep(int)` system call, declared to user programs in `user/user.h`. Add a thin user-space wrapper in `user/sleep.c`, then list the executable in `UPROGS` so `mkfs` includes it in `fs.img`.

**Tech Stack:** C, xv6 user library, GNU Make, QEMU, the course `grade-lab-util` harness.

---

### Task 1: Add and verify the sleep user utility

**Files:**
- Create: `user/sleep.c`
- Modify: `Makefile:136-153`
- Test: `grade-lab-util` sleep tests and interactive xv6 shell

- [ ] **Step 1: Run the failing course test**

Run:

```bash
./grade-lab-util sleep
```

Expected: FAIL because xv6 cannot execute the absent `sleep` program.

- [ ] **Step 2: Create the user program**

Create `user/sleep.c` with:

```c
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  if(argc != 2){
    fprintf(2, "Usage: sleep ticks\\n");
    exit(1);
  }

  sleep(atoi(argv[1]));
  exit(0);
}
```

- [ ] **Step 3: Register the program in the initial xv6 file system**

In the `UPROGS` list in `Makefile`, insert `$U/_sleep\\` after `$U/_sh\\`:

```make
	$U/_rm\\
	$U/_sh\\
	$U/_sleep\\
	$U/_stressfs\\
```

- [ ] **Step 4: Run the course test and verify it passes**

Run:

```bash
./grade-lab-util sleep
```

Expected: Every sleep test reports `OK` and the final score for the selected test is full credit.

- [ ] **Step 5: Verify interactively in xv6**

Run:

```bash
make qemu
```

At the xv6 `$` prompt, run:

```text
sleep 10
```

Expected: xv6 returns to `$` after roughly one second. Exit QEMU with `Ctrl-a`, then `x`.

- [ ] **Step 6: Commit the completed exercise**

Run:

```bash
git add user/sleep.c Makefile
git commit -m "feat(util): add sleep command"
git status
```

Expected: `git status` reports a clean working tree.

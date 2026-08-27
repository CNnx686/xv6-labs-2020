# Utilities Lab Design

**Scope:** Complete the five required exercises in the MIT 6.S081 2020
"Xv6 and Unix utilities" lab: `sleep`, `pingpong`, `primes`, `find`, and
`xargs`. The optional `uptime` challenge is explicitly out of scope.

## Repository and branch

All work stays on the local `solution-util` branch in
`/home/cnnx686/xv6-labs-2020`. The existing `sleep` implementation is the
first completed exercise. Each remaining exercise adds one user program under
`user/` and registers it in the `UPROGS` list in `Makefile` so that `mkfs`
places it in xv6's initial file system.

## Completion order

1. `sleep` — already complete and passing its three official tests.
2. `pingpong` — exchange one byte through two pipes between parent and child.
3. `primes` — recursively create a pipe-and-process prime-sieve pipeline for
   the integers 2 through 35.
4. `find` — recursively walk directory entries and print paths whose final
   name equals the requested name.
5. `xargs` — read one input line at a time and invoke the requested command
   with the original command arguments plus that line's words.

This order follows the official lab and introduces process/pipe basics before
the recursive pipe graph, directory traversal, and command execution.

## Program boundaries

| Program | New source file | Main dependencies | Required observable behavior |
| --- | --- | --- | --- |
| `sleep` | `user/sleep.c` | `atoi`, `sleep`, `fprintf`, `exit` | Sleeps for its one tick argument; reports missing arguments. |
| `pingpong` | `user/pingpong.c` | `pipe`, `fork`, `read`, `write`, `close`, `getpid`, `wait` | Child prints `received ping`; parent prints `received pong`. |
| `primes` | `user/primes.c` | `pipe`, `fork`, `read`, `write`, `close`, `wait` | Prints every prime from 2 through 35. |
| `find` | `user/find.c` | `open`, `fstat`, `read`, `strcmp`, `memmove`, `printf` | Recursively prints every matching path without descending into `.` or `..`. |
| `xargs` | `user/xargs.c` | `read`, `fork`, `exec`, `wait`, `MAXARG` | Runs one command for every newline-delimited input record. |

No kernel system calls, kernel files, or shell behavior will be changed for
this required lab.

## Verification rules

Each exercise follows a red-green workflow:

1. Run its official focused grader before adding the program and record the
   expected failure caused by its absence.
2. Implement the smallest program that satisfies the official specification.
3. Run the focused grader until it passes.
4. Run the official interactive example in xv6 and preserve the meaningful
   output as evidence for the report.
5. Run `git diff --check`, commit the source and corresponding report update,
   and keep the working tree clean.

At the end, create `time.txt` containing the author's real integer hour total,
commit it, and run `make grade` from the lab root. Completion requires all
utilities tests to pass, including the grader's one-point `time` check.

## Report design

The report is one Chinese Markdown file at `reports/utilities-report.md`.
All prose, headings, explanations, issue analysis, and learning summaries are
written in Chinese. It begins with the lab objective, environment, and a
completion table. It has five feature sections in completion order.
Every section contains:

1. Objective and official behavioral requirement.
2. Design and the relevant xv6 interfaces/files studied.
3. A concise explanation of the author's own key code, not copied third-party
   prose or source.
4. Focused grader command and actual result.
5. Manual xv6 command/output and an evidence screenshot reference.
6. Any genuine issue encountered and its resolution; if none occurred, state
   that clearly rather than inventing one.
7. A short learning summary.

Screenshots are saved under `reports/assets/utilities/` using stable names
such as `01-sleep-grade.png` and `01-sleep-qemu.png`. `sleep` is completed in
code but its report section and evidence are created first, before beginning
`pingpong`. The final report adds a complete test summary, the actual Git
commit history, and a submission checklist consistent with the course PDF.

## GitHub publication

Keep the MIT course remote named `origin`. After the author confirms creation
of the empty public repository `CNnx686/xv6-labs-2020`, add it as the separate
`github` remote and push local `solution-util` to remote `main`. Only after a
successful push may the report include the verified repository URL. Before
that point, the report must say that the remote link has not yet been created;
it must not contain an invented URL.

## Non-goals and safeguards

- Do not implement challenge exercises.
- Do not copy the referenced student's code, text, identity, screenshots, or
  test evidence; use it only as a high-level structural example.
- Do not claim a screenshot, test result, remote repository, or submission
  that has not actually been produced.
- Do not push to GitHub or submit to MIT's hand-in service without explicit
  authorization from the author.

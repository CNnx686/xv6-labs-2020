# xv6 util sleep design

## Scope

Implement only the required `sleep` utility in the 2020 `util` lab. Optional
utilities such as `uptime` are out of scope.

## Files

- Create `user/sleep.c`.
- Modify `Makefile` to append `$U/_sleep\` to `UPROGS`.

## Behavior

`sleep` requires exactly one tick-count argument. On invalid argument count it
prints a usage message to file descriptor 2 and exits with status 1. Otherwise
it converts the argument with xv6's `atoi()`, calls the existing `sleep(int)`
system call, and exits with status 0.

## Verification

First run `./grade-lab-util sleep` before creating the program; it must fail
because xv6 cannot execute `sleep`. After implementation, the same command
must pass. Confirm interactively with `make qemu` followed by `sleep 10`.

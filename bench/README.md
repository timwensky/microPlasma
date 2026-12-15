# microPlasma measurements

Programs that measure what the kernel costs, on an STM32L4S5 or STM32L4R5 with
an ST-LINK. They need nothing of the board but the chip and the debug port:
the clock comes from the internal MSI through the PLL, no crystal. Whatever
the option bytes of the chip say, the programs run: they point the vector
table at their own (with `BFB2` set, address 0 shows the system bootloader),
and an independent watchdog started in hardware (`IWDG_SW` = 0) is stretched
to about 32 s and refreshed after every measurement.

The same measurements run against FreeRTOS as well, on the same board with the
same compiler; the comparison is at the end of this page.

## What is measured

| Group | Measurements |
|---|---|
| Task switch | `Yield()` between two tasks of one priority, and with no other task ready; a semaphore, a signal, a notification, a queue, a mailbox, a stack, a dynqueue and flags waking a more urgent task; the semaphore with both tasks using the FPU |
| The whole round | each of those wakes until it returns: the woken task has taken the item and waits again, the waking task runs on |
| Waking a less urgent task | the same wakes when the waiting task is less urgent: it only becomes ready, no switch follows |
| Interrupts | from a software trigger (`NVIC->STIR`) to the first line of the handler; to the task the handler wakes; the latency of an interrupt above the barrier of the kernel (more urgent than `mP_NVIC_HIGHEST_PRIORITY`) and of one below it, at `mP_NVIC_LOWEST_PRIORITY`, the least urgent priority an interrupt of the application should have, each over 100 000 interrupts while two tasks keep the kernel busy |
| Primitives | every primitive without contention: give and take, lock and unlock, set and wait |
| Locks with a waiting task | `mP::lock` and `mP::mutexslim` held by a less urgent task while a more urgent one asks for them: handing over to the holder, back to the waiting task, and the whole wait while a third task between them wants to compute |
| Data transfer | queue (`uint32_t`, 64 bytes, a moved `std::string`), mailbox, stack, dynqueue, list, mempool |
| The heap | `new` and `delete` of 16, 128 and 1024 bytes, each timed by itself; `new` with holes in front of the free block; with the garbage collection in deferred mode also `delete` while its list is full |
| `select()` | over 2, 4 and 8 queues, the item in the first or the last; sending the item into a watched queue; a task waiting in `select()` over 2 and 8 queues woken by a send into the last, and its whole round; over 8 queues with a false alarm in each of the seven before the one with the item; over 2 queues, the first holding two items, while a more urgent task waits on the same selector for another queue |
| Time | the cost of a tick with 0, 1, 8, 32 waiting tasks; the interval between wake-ups of `DelayUntil()` and of a timer |
| Scheduling | the task switch with 1, 2, 8, 28 priorities holding ready tasks |
| Sizes | the control block behind every handle; code and data of a minimal program |

## How

- **Counter:** `DWT->CYCCNT`, the cycle counter of the core. A measurement
  reads it before and after; what reading it twice costs is taken off.
- **Statistics:** every measurement runs 1 000 times; minimum, mean and
  maximum. The tick runs as in operation: the minimum is the undisturbed case,
  the maximum shows what a tick in between costs.
- **Output:** after each group, through semihosting into the Terminal I/O of
  C-SPY, one line per measurement. The lines of a group are collected and
  written in one piece: on the board each write stops the core until the
  debugger has fetched it.
- **Clock:** 120 MHz (range 1 boost, 5 wait states, ART accelerator on), and
  80 MHz (range 1 normal, 3 wait states) for comparison.
- **Configurations:** the template configuration for everything but
  `select()` (`mP_SUPPORT_SELECT=1`) and the tick (`mP_TICKLESS_MODE=1`), each
  a build of its own, so that no switch changes the other numbers.
- **The FPU:** a task that has used it once keeps its FPU registers, and every
  later switch of that task saves and restores them. Only the measurement
  with the FPU uses it, and it runs last.

The program is built like an application: one object owns every group, each
group owns its tasks and objects as members, created in its constructor -
microPlasma is up before `main()`, a task can be created anywhere.

## Running them

From a Git Bash, the board at the ST-LINK:

```bash
DEVICE=<folder of stm32l4xx.h> bash bench/run.sh hw          # 120 MHz
DEVICE=<folder of stm32l4xx.h> bash bench/run.sh hw 80       # 80 MHz
python -B -I bench/table.py <OUT of the first>/bench.txt <OUT of the second>/bench.txt
```

The same against FreeRTOS, its kernel in a folder of its own (it is not part
of this repository):

```bash
FREERTOS=<folder of the FreeRTOS kernel> DEVICE=<folder of stm32l4xx.h> bash bench/run.sh freertos      # 120 MHz
FREERTOS=<folder of the FreeRTOS kernel> DEVICE=<folder of stm32l4xx.h> bash bench/run.sh freertos 80   # 80 MHz
python -B -I bench/table.py <OUT of microPlasma>/bench.txt <OUT of FreeRTOS>/bench.txt
```

`run.sh sim` runs the measurements of microPlasma in the C-SPY simulator to
check the flow, each 50 times instead of 1 000; the simulator has no cycle
counter of its own, `run.sh` answers each read of `DWT->CYCCNT` with the
cycle count of the simulator. Those numbers are not the cycles of a real
core.

`DEVICE` is the folder of the CMSIS device headers of the STM32L4,
`FREERTOS` the folder of the FreeRTOS kernel (`tasks.c`, `include/`,
`portable/`), `IAR` the folder of the Embedded Workbench if not
`/c/iar/ewarm-9.70.1`, `OUT` the folder for what a run produces
(`$TEMP/microPlasma_bench`).

## Results

Measured in December 2026 on an STM32L4S5ZI with IAR EWARM 9.70.1 (`-Ohs`)
and the template configuration of the kernel. All values are cycles of the
core; the µs column is the mean.

### At a glance, 120 MHz

| | cycles | µs |
|---|---:|---:|
| `Yield()` to a task of the same priority | 141 | 1.18 |
| `Yield()` with no other task of the same priority ready | 29 | 0.24 |
| a semaphore waking a more urgent task | 434 | 3.62 |
| the same, both tasks using the FPU | 544 | 4.53 |
| a queue waking a more urgent task, the whole round until it waits again | 1258 | 10.48 |
| from the interrupt to the task its handler wakes | 522 | 4.35 |
| latency of an interrupt above the barrier, at most | 55 | 0.46 |
| latency of an interrupt below the barrier, mean | 53 | 0.44 |
| an `mP::lock` handed back to a more urgent task waiting for it | 210 | 1.75 |
| a semaphore released and taken, nobody waiting | 117 | 0.98 |
| a `uint32_t` through a queue, nobody waiting | 189 | 1.57 |
| `new`, 16, 128 or 1024 bytes, no block of its size waiting in the garbage lists | 106 | 0.88 |
| `delete`, any size | 49 | 0.41 |
| `new` and `delete` in turn, 32 bytes | 128 | 1.07 |
| a tick, however many tasks wait | 43 | 0.36 |

The smallest program with the kernel, two tasks and a semaphore, is 8 KB of
code (see the end of the results).

### Reading the numbers

- **Minimum and maximum.** The minimum is the undisturbed case. The maximum
  has a tick in between: the tick runs as in operation.
- **120 against 80 MHz.** The primitives take the same cycles at both clocks:
  their code stays in the cache of the flash accelerator. A task switch, the
  way from an interrupt to its task and `select()` run through more code than
  the cache holds; a miss costs five wait states at 120 MHz and three at
  80 MHz. So these take more cycles at 120 MHz - and still less time.
- **From build to build.** With the kernel unchanged, a task switch through a
  primitive moves by up to about 100 cycles at 120 MHz from one build of the
  measurements to the next, the whole round of a wake by up to about 150:
  which lines the cache keeps depends on where the linker puts the code.
  Differences of that size are no finding there; what stays in the cache is
  exact to the cycle.
- **Inlining.** `mutexslim`, `mailbox`, `stack` and `flags` inline the part of
  an operation that does not wait into every call site and call the parts
  that wait and wake, so their numbers without a waiting task hold in any
  program. The other primitives leave it to the compiler, which inlines an
  operation or calls one shared copy of it depending on the program.
- **The barrier.** An interrupt more urgent than `mP_NVIC_HIGHEST_PRIORITY` is
  never held back by the kernel: its latency is 55 cycles at most at 120 MHz
  and 43 at 80 MHz while two tasks keep the kernel busy - between 44 and 63
  over the runs; what varies is how much of its handler the cache still
  holds. One below the barrier, at `mP_NVIC_LOWEST_PRIORITY`, waits for the
  core lock of the kernel only - the lock of an object it does not use does
  not mask it: 53 cycles on average and 298 at most at 120 MHz, 42 and 282 at
  80 MHz. Its maximum is the longest lock met during the run, not a bound.
  The period of the timer, 1 201 cycles, does not divide the tick: the
  interrupts meet every phase of what the kernel does once per tick.
- **Locks with a waiting task.** When a more urgent task asks for an
  `mP::lock` a less urgent one holds, the holder runs on in its place after
  190 cycles, and 210 cycles after `Unlock()` the waiting task runs on with
  the lock. A third task between them does not get in: the wait is the rest
  of the hold and those two. `mP::mutexslim` suspends the waiting task instead
  (471 cycles to the holder, 413 back) and lifts nobody, so a task between
  them computes first and the waiting task waits for it as well: 5212 cycles
  against 1054 with `lock`, the task between them computing 3 000 cycles and
  the holder holding 500.
- **The heap.** The garbage collection of the template is in recycle mode:
  `delete` puts a block into the garbage list of its size, 49 cycles, and the
  next `new` of that size takes it from there without searching the heap -
  `new` and `delete` in turn cost 128 cycles together. A `new` that finds its
  list empty takes 106 for 16, 128 and 1024 bytes alike: it searches the free
  list of the heap from its front for the first block large enough and carves
  from its end, so its time depends on how many free blocks lie in front of
  that one, not on the size. Holes in front of it - static objects deleted at
  run time and the stacks of tasks that end leave them - make it walk past
  them: 367 cycles with 32 holes, about 8 for each. The manual has the
  deferred mode beside it (§7.4). The tasks of these measurements end with
  their group, so they are created `SHORT_LIVED`: their stacks come from the
  dynamic end of the heap.
- **Independent of the load.** A task switch costs the same with 1 or 28
  priorities holding ready tasks: the scheduler finds the most urgent one
  with a single instruction. A tick costs the same with 1 or 32 waiting
  tasks: they are sorted by their timeout, and the tick looks at the first.
- **`Yield()`** with no other task of its priority ready returns after 29
  cycles, without a switch.
- **The FPU.** Tasks that use it make a switch dearer by 94 cycles at least
  and 110 on average at 120 MHz: the switch saves and restores its registers
  as well.
- **The whole round.** A queue that wakes a more urgent task costs 710 cycles
  until the woken task has the item, and 1258 until the send returns: by then
  the woken task has taken the item and waits again. Through a semaphore it
  is 434 and 908. A less urgent task is only made ready, no switch follows:
  306 cycles for a semaphore, 424 for a queue, 343 for flags.
- **Periodic wake-ups.** `DelayUntil()` and a timer with a period of one tick
  wake one tick apart on average, never more than 102 cycles off it.
- **`select()`** looks only at the sources whose bits are set: 907 cycles
  over 2 queues with the item in the first, 1201 over 8, at 120 MHz - about
  50 for each queue more. An empty queue before the one with the item adds
  about 13: 1293 cycles over 8 with the item in the last. Sending the item
  into a watched queue costs 449. A task waiting in `select()` has the item
  1537 cycles after the send over 2 queues, 1627 over 8; the whole round
  until it waits again is 2553 and 3028 cycles.

### Task switch

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `switch.yield` | 141 | 141 | 198 | 1.18 | 141 | 141 | 182 | 1.76 |
| `switch.yield_alone` | 29 | 29 | 70 | 0.24 | 29 | 29 | 48 | 0.36 |
| `switch.semaphore` | 430 | 434 | 557 | 3.62 | 359 | 359 | 461 | 4.49 |
| `switch.semaphore_fpu` | 524 | 544 | 700 | 4.53 | 449 | 473 | 581 | 5.91 |
| `switch.signal` | 496 | 496 | 626 | 4.13 | 399 | 401 | 507 | 5.01 |
| `switch.notify` | 368 | 368 | 489 | 3.07 | 297 | 297 | 391 | 3.71 |
| `switch.queue` | 706 | 710 | 833 | 5.92 | 540 | 540 | 634 | 6.75 |
| `switch.mailbox` | 551 | 551 | 688 | 4.59 | 427 | 427 | 524 | 5.34 |
| `switch.stack` | 576 | 580 | 712 | 4.83 | 447 | 451 | 545 | 5.64 |
| `switch.dynqueue` | 587 | 610 | 1057 | 5.08 | 485 | 499 | 754 | 6.24 |
| `switch.flags` | 531 | 535 | 676 | 4.46 | 426 | 426 | 522 | 5.33 |

### The whole round: a waiting task woken, the item taken, waiting again

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `cycle.semaphore` | 903 | 908 | 1101 | 7.57 | 757 | 758 | 871 | 9.47 |
| `cycle.semaphore_fpu` | 1144 | 1161 | 1467 | 9.68 | 952 | 972 | 1194 | 12.15 |
| `cycle.signal` | 1061 | 1062 | 1225 | 8.85 | 843 | 844 | 958 | 10.55 |
| `cycle.notify` | 897 | 927 | 1097 | 7.72 | 714 | 745 | 850 | 9.31 |
| `cycle.queue` | 1253 | 1258 | 1431 | 10.48 | 967 | 968 | 1068 | 12.10 |
| `cycle.mailbox` | 1178 | 1179 | 1319 | 9.82 | 901 | 902 | 1001 | 11.28 |
| `cycle.stack` | 1139 | 1190 | 1334 | 9.92 | 881 | 925 | 1023 | 11.56 |
| `cycle.dynqueue` | 1073 | 1099 | 1589 | 9.16 | 870 | 886 | 1206 | 11.07 |
| `cycle.flags` | 1148 | 1149 | 1301 | 9.57 | 912 | 914 | 1015 | 11.43 |

### Waking a less urgent task: no switch follows

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `ready.semaphore` | 306 | 306 | 306 | 2.55 | 231 | 231 | 231 | 2.89 |
| `ready.signal` | 267 | 267 | 267 | 2.23 | 201 | 201 | 201 | 2.51 |
| `ready.notify` | 254 | 254 | 254 | 2.12 | 181 | 181 | 181 | 2.26 |
| `ready.queue` | 424 | 424 | 424 | 3.53 | 316 | 316 | 316 | 3.95 |
| `ready.mailbox` | 361 | 361 | 361 | 3.01 | 256 | 256 | 256 | 3.20 |
| `ready.stack` | 381 | 381 | 381 | 3.17 | 273 | 273 | 273 | 3.41 |
| `ready.dynqueue` | 376 | 389 | 593 | 3.24 | 279 | 289 | 443 | 3.61 |
| `ready.flags` | 343 | 343 | 343 | 2.86 | 253 | 253 | 253 | 3.16 |

### Interrupts

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `irq.entry` | 24 | 24 | 52 | 0.20 | 24 | 24 | 42 | 0.30 |
| `irq.to_task` | 520 | 522 | 634 | 4.35 | 445 | 445 | 537 | 5.56 |
| `irq.above_barrier` | 32 | 39 | 55 | 0.33 | 27 | 34 | 43 | 0.42 |
| `irq.below_barrier` | 32 | 53 | 298 | 0.44 | 26 | 42 | 282 | 0.53 |

### Scheduling with more ready priorities

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `scaling.1_priority` | 119 | 119 | 176 | 0.99 | 119 | 119 | 165 | 1.49 |
| `scaling.2_priorities` | 119 | 119 | 155 | 0.99 | 119 | 119 | 166 | 1.49 |
| `scaling.8_priorities` | 119 | 119 | 176 | 0.99 | 119 | 119 | 166 | 1.49 |
| `scaling.28_priorities` | 119 | 119 | 173 | 0.99 | 119 | 119 | 166 | 1.49 |

### Cost of a tick

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tick.0_waiting` | 39 | 39 | 88 | 0.33 | 39 | 39 | 64 | 0.49 |
| `tick.1_waiting` | 43 | 43 | 94 | 0.36 | 43 | 43 | 68 | 0.54 |
| `tick.8_waiting` | 43 | 43 | 94 | 0.36 | 43 | 43 | 68 | 0.54 |
| `tick.32_waiting` | 43 | 43 | 94 | 0.36 | 43 | 43 | 68 | 0.54 |

### Periodic wake-ups: interval in cycles

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `time.delayuntil` | 119957 | 119999 | 120052 | 999.99 | 79945 | 79999 | 80035 | 999.99 |
| `time.timer` | 119937 | 119999 | 120086 | 999.99 | 79898 | 80000 | 80059 | 1000.00 |

### select()

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `select.send` | 449 | 449 | 580 | 3.74 | 336 | 351 | 450 | 4.39 |
| `select.2_first` | 906 | 907 | 1059 | 7.56 | 685 | 685 | 796 | 8.56 |
| `select.2_last` | 896 | 897 | 1035 | 7.47 | 696 | 696 | 801 | 8.70 |
| `select.4_first` | 990 | 991 | 1131 | 8.26 | 778 | 778 | 888 | 9.72 |
| `select.4_last` | 1026 | 1027 | 1180 | 8.56 | 809 | 809 | 964 | 10.11 |
| `select.8_first` | 1199 | 1201 | 1380 | 10.01 | 961 | 963 | 1101 | 12.04 |
| `select.8_last` | 1291 | 1293 | 1774 | 10.78 | 1048 | 1050 | 1517 | 13.12 |
| `select.wake_2` | 1536 | 1537 | 1668 | 12.81 | 1172 | 1173 | 1277 | 14.66 |
| `select.wake_8` | 1626 | 1627 | 1750 | 13.56 | 1262 | 1263 | 1361 | 15.79 |
| `select.cycle_2` | 2551 | 2553 | 2722 | 21.27 | 1933 | 1935 | 2057 | 24.19 |
| `select.cycle_8` | 3025 | 3028 | 3173 | 25.23 | 2330 | 2332 | 2437 | 29.15 |
| `select.8_stale` | 2480 | 2483 | 2636 | 20.69 | 2190 | 2193 | 2298 | 27.41 |
| `select.2_shared` | 712 | 712 | 845 | 5.93 | 538 | 538 | 645 | 6.72 |

### Locks with a waiting task

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `contention.lock_substitute` | 190 | 190 | 313 | 1.58 | 174 | 178 | 272 | 2.23 |
| `contention.lock_handoff` | 210 | 210 | 325 | 1.75 | 193 | 193 | 287 | 2.41 |
| `contention.lock_inversion` | 1053 | 1054 | 1295 | 8.78 | 1019 | 1023 | 1159 | 12.79 |
| `contention.mutexslim_block` | 469 | 471 | 610 | 3.92 | 380 | 380 | 477 | 4.75 |
| `contention.mutexslim_handoff` | 413 | 413 | 525 | 3.44 | 335 | 335 | 340 | 4.19 |
| `contention.mutexslim_inversion` | 5209 | 5212 | 5598 | 43.43 | 4899 | 4902 | 5159 | 61.27 |

### The heap: new and delete

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `heap.new_delete` | 128 | 128 | 269 | 1.07 | 128 | 128 | 229 | 1.60 |
| `heap.new_16` | 106 | 106 | 109 | 0.88 | 106 | 106 | 211 | 1.32 |
| `heap.delete_16` | 49 | 49 | 49 | 0.41 | 49 | 49 | 152 | 0.61 |
| `heap.new_128` | 106 | 106 | 109 | 0.88 | 106 | 106 | 212 | 1.32 |
| `heap.delete_128` | 49 | 49 | 49 | 0.41 | 49 | 49 | 151 | 0.61 |
| `heap.new_1024` | 106 | 106 | 241 | 0.88 | 106 | 106 | 211 | 1.32 |
| `heap.delete_1024` | 49 | 49 | 49 | 0.41 | 49 | 49 | 49 | 0.61 |
| `heap.new_holes` | 367 | 367 | 568 | 3.06 | 367 | 367 | 492 | 4.59 |

### Primitives and data transfer, without contention

Cycles (120 MHz / 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `semaphore.release_wait` | 117 | 117 | 252 | 0.97 | 117 | 117 | 219 | 1.46 |
| `lock.lock_unlock` | 62 | 62 | 134 | 0.52 | 62 | 62 | 133 | 0.78 |
| `mutex.retain_release` | 62 | 62 | 133 | 0.52 | 62 | 62 | 135 | 0.78 |
| `mutexslim.retain_release` | 68 | 68 | 140 | 0.57 | 68 | 68 | 141 | 0.85 |
| `rdwrlock.reader` | 82 | 82 | 150 | 0.68 | 82 | 82 | 154 | 1.02 |
| `rdwrlock.writer` | 129 | 129 | 235 | 1.07 | 129 | 129 | 203 | 1.61 |
| `flags.set_wait_reset` | 128 | 128 | 248 | 1.07 | 128 | 128 | 200 | 1.60 |
| `event.set_wait` | 85 | 85 | 209 | 0.71 | 85 | 85 | 132 | 1.06 |
| `integral.increment` | 93 | 93 | 165 | 0.78 | 93 | 93 | 165 | 1.16 |
| `countdown.decrement` | 58 | 58 | 100 | 0.48 | 58 | 58 | 130 | 0.72 |
| `signal.self_await` | 61 | 61 | 124 | 0.51 | 61 | 61 | 133 | 0.76 |
| `notify.self_clear` | 45 | 45 | 85 | 0.38 | 45 | 45 | 118 | 0.56 |
| `queue.u32_send_receive` | 189 | 189 | 400 | 1.57 | 189 | 189 | 291 | 2.36 |
| `queue.64b_send_receive` | 266 | 266 | 390 | 2.22 | 266 | 266 | 364 | 3.33 |
| `queue.string_move` | 402 | 403 | 643 | 3.36 | 402 | 403 | 591 | 5.04 |
| `mailbox.send_receive` | 112 | 112 | 237 | 0.93 | 112 | 112 | 211 | 1.40 |
| `stack.push_pop` | 123 | 123 | 231 | 1.02 | 123 | 123 | 195 | 1.54 |
| `dynqueue.send_receive` | 197 | 216 | 626 | 1.80 | 197 | 210 | 482 | 2.62 |
| `list.add_remove` | 151 | 151 | 245 | 1.26 | 151 | 151 | 249 | 1.89 |
| `mempool.malloc_free` | 194 | 194 | 334 | 1.62 | 194 | 194 | 292 | 2.42 |

### Sizes (configuration base)

| | bytes |
|---|---:|
| `size.handle` | 8 |
| `size.task` | 168 |
| `size.task_stack_min` | 512 |
| `size.timer` | 168 |
| `size.semaphore` | 60 |
| `size.lock` | 48 |
| `size.mutex` | 48 |
| `size.mutexslim` | 60 |
| `size.rdwrlock` | 64 |
| `size.flags` | 56 |
| `size.event` | 56 |
| `size.integral` | 56 |
| `size.countdown` | 56 |
| `size.queue` | 88 |
| `size.mailbox` | 72 |
| `size.stack` | 80 |
| `size.dynqueue` | 92 |
| `size.list` | 60 |
| `size.mempool` | 72 |

`size.handle` is what an object of the application holds: the pointer to its
control block and the one to its virtual functions. A task adds its stack to
its control block, at least `mP_MINIMUM_STACK_SIZE` words
(`size.task_stack_min`); a queue, a stack or a mailbox the room for its items.
With `mP_SUPPORT_SELECT` every control block grows by 4 bytes, but those of a
task, a timer, a lock and a mutex.

### The smallest program

[`minimal.cpp`](minimal.cpp): two tasks and a semaphore between them, the
template configuration, no `printf()`.

| | bytes |
|---|---:|
| code, start-up of the C library included | 8356 |
| constant data, the vector table (444) included | 804 |
| static data of the kernel and the program, besides the heap | 236 |
| the heap of the kernel, `mP_HEAP_SIZE` of the template: control blocks and stacks come from it | 81920 |

## microPlasma and FreeRTOS

The same measurements against FreeRTOS V11.3.3: the same board and clocks,
the same compiler and switches, the same board file, counter and output
([`freertos/`](freertos/)). FreeRTOS is set for speed in
[`freertos/FreeRTOSConfig.h`](freertos/FreeRTOSConfig.h): no `configASSERT`,
no stack check, no trace, no hooks; the next task found with `CLZ`, 32
priorities, no time slicing, a tick of 1 ms, the barrier at priority 8, heap_4
as large as the heap of microPlasma.

Each measurement calls what FreeRTOS has for it, with the same priorities
relative to each other. What FreeRTOS does not have is not built after: it
stays empty (—).

| microPlasma | FreeRTOS |
|---|---|
| `Yield()` | `taskYIELD()` |
| `semaphore` | counting semaphore, `xSemaphoreGive()` / `xSemaphoreTake()`; in the handler `xSemaphoreGiveFromISR()` and `portYIELD_FROM_ISR()` |
| signals | the bits of the task notification: `xTaskNotify( eSetBits )` / `xTaskNotifyWait()` |
| notification | `xTaskNotifyGive()` / `ulTaskNotifyTake()` |
| `mutex` | mutex |
| `mutexslim` | recursive mutex: a timeout as `mutexslim`, but priority inheritance as well |
| `lock` with a waiting task | mutex: FreeRTOS lifts the holder to the priority of the waiting task, as `lock` lets the holder run in its place |
| `mutexslim` with a waiting task | binary semaphore used as a lock: no inheritance, as `mutexslim` |
| `flags` | event group: set, wait, clear |
| `queue`, `mailbox` | queue; the mailbox a queue of length 1, written with `xQueueOverwrite()` |
| `new` / `delete` | `pvPortMalloc()` / `vPortFree()`, heap_4; `vPortFree()` gives the block back at once, FreeRTOS has no garbage list |
| `select()` | a queue set: `xQueueSelectFromSet()`, then the item from the queue it returns |
| `DelayUntil()`, timer | `xTaskDelayUntil()`, software timer |
| a tick: `ExecuteTick()` in the tickless configuration | the SysTick handler of FreeRTOS, timed from its start to its return: FreeRTOS has no call to count a tick from outside |
| `lock`, `rdwrlock`, `event`, `integral`, `countdown`, a moved `std::string`, `stack`, `dynqueue`, `list`, `mempool` | — |

What FreeRTOS makes different:

- **Priorities.** microPlasma counts 0 as the most urgent, FreeRTOS 31:
  priority p becomes 31 - p. FreeRTOS keeps its idle task on priority 0 of
  the 32, so the two tasks that keep the kernel busy during the latency
  measurements share their priority with it; the idle task of microPlasma has
  a priority of its own.
- **Tasks** are created in an `Initialize()` before `vTaskStartScheduler()`,
  the usual form in FreeRTOS; a member function is the body through a static
  bridge.
- **Queue sets** add to every send to a queue: only the image for the queue
  sets has them (`configUSE_QUEUE_SETS`), as only the image for `select()` has
  `mP_SUPPORT_SELECT`.
- **Software timers** run in one timer task of FreeRTOS, at the priority of
  the timer in the measurement of microPlasma.
- **The interrupt below the barrier** sits at priority 13 in both, an
  ordinary priority of the application in either kernel. microPlasma runs its
  own tick at 14, FreeRTOS at 15.

### At a glance, 120 MHz

Mean cycles:

| | microPlasma | FreeRTOS |
|---|---:|---:|
| `Yield()` to a task of the same priority | 141 | 118 |
| `Yield()` with no other task of the same priority ready | 29 | 116 |
| a semaphore waking a more urgent task | 434 | 590 |
| the same, both tasks using the FPU | 544 | 747 |
| a notification waking a more urgent task | 368 | 493 |
| a queue waking a more urgent task | 710 | 922 |
| the same, the whole round until it waits again | 1258 | 2152 |
| a queue waking a less urgent task, no switch | 424 | 536 |
| from the interrupt to the task its handler wakes | 522 | 526 |
| latency of an interrupt above the barrier, at most | 55 | 44 |
| latency of an interrupt below the barrier, mean | 53 | 81 |
| the same, at most | 298 | 407 |
| a lock handed back to a more urgent task waiting for it | 210 | 826 |
| its whole wait, a task between them computing | 1054 | 2905 |
| a semaphore released and taken, nobody waiting | 117 | 208 |
| a mutex taken and given, nobody waiting | 62 | 251 |
| a `uint32_t` through a queue, nobody waiting | 189 | 296 |
| `new` / `pvPortMalloc()`, 16 bytes | 106 | 189 |
| `delete` / `vPortFree()` | 49 | 164 |
| the two in turn, 32 bytes | 128 | 346 |
| a tick | 43 | 64 |
| an item sent into a watched queue | 449 | 344 |
| taking it with `select()` / the queue set, 2 queues | 907 | 379 |
| the same, 8 queues, the item in the last | 1293 | 442 |
| a task waiting in `select()` / on the queue set woken, 2 queues | 1537 | 1221 |
| the same, 8 queues | 1627 | 1272 |
| the smallest program, code in bytes | 8356 | 7178 |
| the control block of a task, bytes | 168 | 76 |

### Reading the comparison

- **Waking a more urgent task** takes microPlasma 15 to 372 cycles less: 156
  through a semaphore, 212 through a queue, 372 through a mailbox. The whole
  round - the woken task takes the item and waits again - costs 908 cycles
  against 1760 through a semaphore, 1258 against 2152 through a queue, 1149
  against 1581 through flags and an event group. Waking a less urgent task,
  which switches nothing: 306 against 406 for a semaphore, 424 against 536
  for a queue.
- **`Yield()`** costs 141 cycles against 118 when it switches. The switch
  alone, marked as pending the way every primitive does it, takes 119
  cycles against 118, with 1 as with 28 priorities holding ready tasks
  (`scaling.*`); the rest is the work of `Yield()`: the call and the search
  for the successor. With no other task of its priority ready, microPlasma
  returns after 29 cycles; FreeRTOS goes through its whole switch, 116.
- **Without contention** microPlasma takes 1.5 to 4.7 times fewer cycles: a
  recursive mutex 68 against 322, a mutex 62 against 251, a notification to
  the own task 45 against 195, a queue 189 against 296.
- **A lock with a waiting task.** FreeRTOS lifts the holder of a mutex to the
  priority of the waiting task and lowers it again on giving: 1320 cycles
  until the holder runs, 826 back. microPlasma changes no priority, the
  holder runs in the place of the waiting task: 190 and 210. Both keep a task
  between them out, so the whole wait is 1054 cycles against 2905. Without
  inheritance - `mutexslim`, a binary semaphore in FreeRTOS - the task between
  them gets in first in both: 5212 against 6736.
- **The heap.** `new` takes 106 cycles against 189 for `pvPortMalloc()`, for
  each of the three sizes, while its garbage list is empty. `delete` takes 49
  against 164 for `vPortFree()`: it puts the block into the list of its size,
  and the next `new` of that size takes it from there - the two in turn cost
  128 cycles against 346. With 32 holes in front of the free block: 367
  against 524.
- **A tick** costs 43 cycles against 64, in both however many tasks wait.
- **The same in both:** from the interrupt to its task (522 against 526 at
  120 MHz; at 80 MHz FreeRTOS is faster, 411 against 445), the latency above
  the barrier (both mask with `BASEPRI`, nothing above it is held back), the
  switch with more ready priorities (both find the most urgent with `CLZ`),
  the periodic wake-ups.
- **Below the barrier** an interrupt waits in microPlasma 53 cycles on
  average and 298 at most, in FreeRTOS 81 and 407, at 120 MHz: microPlasma
  holds it back with its core lock only, FreeRTOS with every critical section.
  The maximum is the longest lock met during the run, not a bound.
- **`select()` and queue sets.** FreeRTOS is faster on both halves, and its
  queue set hardly costs more with more queues: the set is itself a queue of
  the handles of its queues that received an item, so taking from it costs
  the same however many queues it has. Every send pays for that with a second
  queue operation, the set has to be as long as all its queues together, and
  only queues and semaphores can be members. `select()` keeps one bit per
  source: every item sets it, and the waiter clears it only when it finds the
  source empty under the source's lock. It looks only where a bit is set:
  nothing gets lost, sources of different kinds and item types mix, and no
  length has to be planned. It asks one thing of the application - not to
  clear these bits itself - and a set bit can be a false alarm that costs a
  look. The price grows with the sources: about 50 cycles for each, and 13
  more for each empty one before the one with the item. With a task waiting,
  FreeRTOS is faster as well: the waiting task has the item after 1221
  cycles against 1537 over 2 queues, after 1272 against 1627 over 8; the
  whole round until it waits again is 2408 against 2553 and 2459 against
  3028.
- **Memory.** Some control blocks of FreeRTOS are smaller: a task 76 bytes
  against 168, an event group 24 against 56 for `flags`, a queue 72 against
  88; a handle is one pointer, in microPlasma two words. Every control block
  of microPlasma starts with the same 48 bytes: 8 of them are what C++ asks
  for - the pointer to the virtual functions and the count of the handles -,
  12 its own lock, 24 targeted masking and 4 the options it was created
  with. The 24 hold for `mP_NVIC_MAX_IxER` 0; with n banks they become
  8 + 8·n, and every control block changes by the difference. A task adds
  40 for the `std::function` of its body, with the library of IAR; libstdc++
  and libc++ take 16. A semaphore, a mutex and a recursive
  mutex are smaller all the same, 60, 48 and 60 bytes against 72: a list of
  waiting tasks costs microPlasma one pointer and FreeRTOS 20 bytes, and the
  semaphores and mutexes of FreeRTOS are queues with two such lists. A timer
  of microPlasma is a task with a stack of its own; a timer of FreeRTOS is 40
  bytes, and all of them run in one timer task. The smallest program with
  FreeRTOS has less code, 7178 bytes against 8356, and more static data, 900
  bytes against 236: FreeRTOS keeps a list of ready tasks for each of its 32
  priorities.
- **The cross-check** `irq.entry`, a bare handler without a kernel, should
  come out the same: 24 cycles against 27. Those 3 cycles are the margin of
  the comparison: apart from the kernel the two programs are alike, not the
  same.
- **At 80 MHz** the picture is the same (below).

### All measurements, 120 MHz

#### Task switch

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `switch.yield` | 141 | 141 | 198 | 1.18 | 118 | 118 | 168 | 0.98 |
| `switch.yield_alone` | 29 | 29 | 70 | 0.24 | 116 | 116 | 232 | 0.97 |
| `switch.semaphore` | 430 | 434 | 557 | 3.62 | 590 | 590 | 665 | 4.92 |
| `switch.semaphore_fpu` | 524 | 544 | 700 | 4.53 | 737 | 747 | 879 | 6.22 |
| `switch.signal` | 496 | 496 | 626 | 4.13 | 511 | 511 | 631 | 4.26 |
| `switch.notify` | 368 | 368 | 489 | 3.07 | 493 | 493 | 684 | 4.11 |
| `switch.queue` | 706 | 710 | 833 | 5.92 | 920 | 922 | 1054 | 7.68 |
| `switch.mailbox` | 551 | 551 | 688 | 4.59 | 923 | 923 | 1048 | 7.69 |
| `switch.stack` | 576 | 580 | 712 | 4.83 | — | — | — | — |
| `switch.dynqueue` | 587 | 610 | 1057 | 5.08 | — | — | — | — |
| `switch.flags` | 531 | 535 | 676 | 4.46 | 674 | 674 | 838 | 5.62 |

#### The whole round: a waiting task woken, the item taken, waiting again

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `cycle.semaphore` | 903 | 908 | 1101 | 7.57 | 1382 | 1760 | 1951 | 14.67 |
| `cycle.semaphore_fpu` | 1144 | 1161 | 1467 | 9.68 | 1620 | 1989 | 2121 | 16.57 |
| `cycle.signal` | 1061 | 1062 | 1225 | 8.85 | 1262 | 1263 | 1395 | 10.53 |
| `cycle.notify` | 897 | 927 | 1097 | 7.72 | 1221 | 1223 | 1749 | 10.19 |
| `cycle.queue` | 1253 | 1258 | 1431 | 10.48 | 2148 | 2152 | 2340 | 17.93 |
| `cycle.mailbox` | 1178 | 1179 | 1319 | 9.82 | 1795 | 2141 | 2317 | 17.84 |
| `cycle.stack` | 1139 | 1190 | 1334 | 9.92 | — | — | — | — |
| `cycle.dynqueue` | 1073 | 1099 | 1589 | 9.16 | — | — | — | — |
| `cycle.flags` | 1148 | 1149 | 1301 | 9.57 | 1579 | 1581 | 1979 | 13.18 |

#### Waking a less urgent task: no switch follows

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `ready.semaphore` | 306 | 306 | 306 | 2.55 | 406 | 406 | 406 | 3.38 |
| `ready.signal` | 267 | 267 | 267 | 2.23 | 347 | 347 | 347 | 2.89 |
| `ready.notify` | 254 | 254 | 254 | 2.12 | 335 | 335 | 335 | 2.79 |
| `ready.queue` | 424 | 424 | 424 | 3.53 | 529 | 536 | 537 | 4.47 |
| `ready.mailbox` | 361 | 361 | 361 | 3.01 | 534 | 534 | 534 | 4.45 |
| `ready.stack` | 381 | 381 | 381 | 3.17 | — | — | — | — |
| `ready.dynqueue` | 376 | 389 | 593 | 3.24 | — | — | — | — |
| `ready.flags` | 343 | 343 | 343 | 2.86 | 472 | 472 | 472 | 3.93 |

#### Interrupts

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `irq.entry` | 24 | 24 | 52 | 0.20 | 27 | 27 | 50 | 0.23 |
| `irq.to_task` | 520 | 522 | 634 | 4.35 | 524 | 526 | 644 | 4.38 |
| `irq.above_barrier` | 32 | 39 | 55 | 0.33 | 22 | 36 | 44 | 0.30 |
| `irq.below_barrier` | 32 | 53 | 298 | 0.44 | 33 | 81 | 407 | 0.68 |

#### Scheduling with more ready priorities

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `scaling.1_priority` | 119 | 119 | 176 | 0.99 | 118 | 118 | 175 | 0.98 |
| `scaling.2_priorities` | 119 | 119 | 155 | 0.99 | 118 | 118 | 269 | 0.98 |
| `scaling.8_priorities` | 119 | 119 | 176 | 0.99 | 118 | 118 | 269 | 0.98 |
| `scaling.28_priorities` | 119 | 119 | 173 | 0.99 | 118 | 118 | 269 | 0.98 |

#### Cost of a tick

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tick.0_waiting` | 39 | 39 | 88 | 0.33 | 64 | 64 | 125 | 0.53 |
| `tick.1_waiting` | 43 | 43 | 94 | 0.36 | 64 | 64 | 105 | 0.53 |
| `tick.8_waiting` | 43 | 43 | 94 | 0.36 | 64 | 64 | 105 | 0.53 |
| `tick.32_waiting` | 43 | 43 | 94 | 0.36 | 64 | 64 | 105 | 0.53 |

#### Periodic wake-ups: interval in cycles

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `time.delayuntil` | 119957 | 119999 | 120052 | 999.99 | 119867 | 119999 | 120000 | 999.99 |
| `time.timer` | 119937 | 119999 | 120086 | 999.99 | 119880 | 119999 | 120059 | 999.99 |

#### select()

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `select.send` | 449 | 449 | 580 | 3.74 | 339 | 344 | 498 | 2.87 |
| `select.2_first` | 906 | 907 | 1059 | 7.56 | 377 | 379 | 582 | 3.16 |
| `select.2_last` | 896 | 897 | 1035 | 7.47 | 390 | 392 | 588 | 3.27 |
| `select.4_first` | 990 | 991 | 1131 | 8.26 | 413 | 415 | 563 | 3.46 |
| `select.4_last` | 1026 | 1027 | 1180 | 8.56 | 419 | 421 | 617 | 3.51 |
| `select.8_first` | 1199 | 1201 | 1380 | 10.01 | 413 | 415 | 563 | 3.46 |
| `select.8_last` | 1291 | 1293 | 1774 | 10.78 | 440 | 442 | 650 | 3.68 |
| `select.wake_2` | 1536 | 1537 | 1668 | 12.81 | 1216 | 1221 | 1383 | 10.18 |
| `select.wake_8` | 1626 | 1627 | 1750 | 13.56 | 1267 | 1272 | 1415 | 10.60 |
| `select.cycle_2` | 2551 | 2553 | 2722 | 21.27 | 2402 | 2408 | 2602 | 20.07 |
| `select.cycle_8` | 3025 | 3028 | 3173 | 25.23 | 2453 | 2459 | 2626 | 20.49 |
| `select.8_stale` | 2480 | 2483 | 2636 | 20.69 | — | — | — | — |
| `select.2_shared` | 712 | 712 | 845 | 5.93 | — | — | — | — |

#### Locks with a waiting task

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `contention.lock_substitute` | 190 | 190 | 313 | 1.58 | 1316 | 1320 | 1503 | 11.00 |
| `contention.lock_handoff` | 210 | 210 | 325 | 1.75 | 825 | 826 | 932 | 6.88 |
| `contention.lock_inversion` | 1053 | 1054 | 1295 | 8.78 | 2905 | 2905 | 3016 | 24.21 |
| `contention.mutexslim_block` | 469 | 471 | 610 | 3.92 | 1071 | 1072 | 1267 | 8.93 |
| `contention.mutexslim_handoff` | 413 | 413 | 525 | 3.44 | 546 | 546 | 729 | 4.55 |
| `contention.mutexslim_inversion` | 5209 | 5212 | 5598 | 43.43 | 6374 | 6736 | 6942 | 56.13 |

#### The heap: new and delete

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `heap.new_delete` | 128 | 128 | 269 | 1.07 | 346 | 346 | 525 | 2.88 |
| `heap.new_16` | 106 | 106 | 109 | 0.88 | 189 | 189 | 405 | 1.57 |
| `heap.delete_16` | 49 | 49 | 49 | 0.41 | 164 | 164 | 348 | 1.37 |
| `heap.new_128` | 106 | 106 | 109 | 0.88 | 189 | 189 | 305 | 1.57 |
| `heap.delete_128` | 49 | 49 | 49 | 0.41 | 164 | 164 | 280 | 1.37 |
| `heap.new_1024` | 106 | 106 | 241 | 0.88 | 189 | 189 | 411 | 1.57 |
| `heap.delete_1024` | 49 | 49 | 49 | 0.41 | 164 | 164 | 280 | 1.37 |
| `heap.new_holes` | 367 | 367 | 568 | 3.06 | 523 | 524 | 668 | 4.37 |

#### Primitives and data transfer, without contention

Cycles (microPlasma 120 MHz / FreeRTOS 120 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `semaphore.release_wait` | 117 | 117 | 252 | 0.97 | 208 | 208 | 368 | 1.73 |
| `lock.lock_unlock` | 62 | 62 | 134 | 0.52 | — | — | — | — |
| `mutex.retain_release` | 62 | 62 | 133 | 0.52 | 251 | 251 | 428 | 2.09 |
| `mutexslim.retain_release` | 68 | 68 | 140 | 0.57 | 322 | 322 | 574 | 2.68 |
| `rdwrlock.reader` | 82 | 82 | 150 | 0.68 | — | — | — | — |
| `rdwrlock.writer` | 129 | 129 | 235 | 1.07 | — | — | — | — |
| `flags.set_wait_reset` | 128 | 128 | 248 | 1.07 | 342 | 342 | 503 | 2.85 |
| `event.set_wait` | 85 | 85 | 209 | 0.71 | — | — | — | — |
| `integral.increment` | 93 | 93 | 165 | 0.78 | — | — | — | — |
| `countdown.decrement` | 58 | 58 | 100 | 0.48 | — | — | — | — |
| `signal.self_await` | 61 | 61 | 124 | 0.51 | 207 | 207 | 345 | 1.73 |
| `notify.self_clear` | 45 | 45 | 85 | 0.38 | 195 | 195 | 314 | 1.62 |
| `queue.u32_send_receive` | 189 | 189 | 400 | 1.57 | 295 | 296 | 519 | 2.47 |
| `queue.64b_send_receive` | 266 | 266 | 390 | 2.22 | 404 | 405 | 563 | 3.38 |
| `queue.string_move` | 402 | 403 | 643 | 3.36 | — | — | — | — |
| `mailbox.send_receive` | 112 | 112 | 237 | 0.93 | 308 | 308 | 467 | 2.57 |
| `stack.push_pop` | 123 | 123 | 231 | 1.02 | — | — | — | — |
| `dynqueue.send_receive` | 197 | 216 | 626 | 1.80 | — | — | — | — |
| `list.add_remove` | 151 | 151 | 245 | 1.26 | — | — | — | — |
| `mempool.malloc_free` | 194 | 194 | 334 | 1.62 | — | — | — | — |

#### Sizes (configuration base)

| | microPlasma | FreeRTOS |
|---|---:|---:|
| `size.handle` | 8 | 4 |
| `size.task` | 168 | 76 |
| `size.task_stack_min` | 512 | 512 |
| `size.timer` | 168 | 40 |
| `size.semaphore` | 60 | 72 |
| `size.lock` | 48 | — |
| `size.mutex` | 48 | 72 |
| `size.mutexslim` | 60 | 72 |
| `size.rdwrlock` | 64 | — |
| `size.flags` | 56 | 24 |
| `size.event` | 56 | — |
| `size.integral` | 56 | — |
| `size.countdown` | 56 | — |
| `size.queue` | 88 | 72 |
| `size.mailbox` | 72 | 72 |
| `size.stack` | 80 | — |
| `size.dynqueue` | 92 | — |
| `size.list` | 60 | — |
| `size.mempool` | 72 | — |

#### The smallest program

[`freertos/minimal.cpp`](freertos/minimal.cpp) against
[`minimal.cpp`](minimal.cpp): two tasks and a semaphore between them, the
configuration of the measurements, no `printf()`. FreeRTOS brings its timer
task along, as its software timers are switched on.

| bytes | microPlasma | FreeRTOS |
|---|---:|---:|
| code, start-up of the C library included | 8356 | 7178 |
| constant data, the vector table (444) included | 804 | 494 |
| static data of the kernel and the program, besides the heap | 236 | 900 |
| the heap of the kernel | 81920 | 81920 |

<details>
<summary>All measurements, 80 MHz</summary>

#### Task switch

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `switch.yield` | 141 | 141 | 182 | 1.76 | 118 | 118 | 161 | 1.48 |
| `switch.yield_alone` | 29 | 29 | 48 | 0.36 | 116 | 116 | 213 | 1.45 |
| `switch.semaphore` | 359 | 359 | 461 | 4.49 | 466 | 466 | 595 | 5.83 |
| `switch.semaphore_fpu` | 449 | 473 | 581 | 5.91 | 564 | 583 | 698 | 7.29 |
| `switch.signal` | 399 | 401 | 507 | 5.01 | 420 | 420 | 549 | 5.25 |
| `switch.notify` | 297 | 297 | 391 | 3.71 | 407 | 407 | 534 | 5.09 |
| `switch.queue` | 540 | 540 | 634 | 6.75 | 672 | 674 | 775 | 8.43 |
| `switch.mailbox` | 427 | 427 | 524 | 5.34 | 682 | 682 | 783 | 8.53 |
| `switch.stack` | 447 | 451 | 545 | 5.64 | — | — | — | — |
| `switch.dynqueue` | 485 | 499 | 754 | 6.24 | — | — | — | — |
| `switch.flags` | 426 | 426 | 522 | 5.33 | 495 | 495 | 627 | 6.19 |

#### The whole round: a waiting task woken, the item taken, waiting again

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `cycle.semaphore` | 757 | 758 | 871 | 9.47 | 1056 | 1392 | 1530 | 17.40 |
| `cycle.semaphore_fpu` | 952 | 972 | 1194 | 12.15 | 1268 | 1584 | 1737 | 19.80 |
| `cycle.signal` | 843 | 844 | 958 | 10.55 | 983 | 984 | 1117 | 12.30 |
| `cycle.notify` | 714 | 745 | 850 | 9.31 | 952 | 953 | 1370 | 11.91 |
| `cycle.queue` | 967 | 968 | 1068 | 12.10 | 1620 | 1624 | 1773 | 20.30 |
| `cycle.mailbox` | 901 | 902 | 1001 | 11.28 | 1315 | 1623 | 1773 | 20.29 |
| `cycle.stack` | 881 | 925 | 1023 | 11.56 | — | — | — | — |
| `cycle.dynqueue` | 870 | 886 | 1206 | 11.07 | — | — | — | — |
| `cycle.flags` | 912 | 914 | 1015 | 11.43 | 1168 | 1169 | 1526 | 14.61 |

#### Waking a less urgent task: no switch follows

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `ready.semaphore` | 231 | 231 | 231 | 2.89 | 299 | 299 | 299 | 3.74 |
| `ready.signal` | 201 | 201 | 201 | 2.51 | 248 | 248 | 248 | 3.10 |
| `ready.notify` | 181 | 181 | 181 | 2.26 | 242 | 242 | 242 | 3.02 |
| `ready.queue` | 316 | 316 | 316 | 3.95 | 374 | 380 | 381 | 4.75 |
| `ready.mailbox` | 256 | 256 | 256 | 3.20 | 380 | 380 | 380 | 4.75 |
| `ready.stack` | 273 | 273 | 273 | 3.41 | — | — | — | — |
| `ready.dynqueue` | 279 | 289 | 443 | 3.61 | — | — | — | — |
| `ready.flags` | 253 | 253 | 253 | 3.16 | 335 | 335 | 335 | 4.19 |

#### Interrupts

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `irq.entry` | 24 | 24 | 42 | 0.30 | 27 | 27 | 40 | 0.34 |
| `irq.to_task` | 445 | 445 | 537 | 5.56 | 411 | 411 | 419 | 5.14 |
| `irq.above_barrier` | 27 | 34 | 43 | 0.42 | 22 | 27 | 33 | 0.34 |
| `irq.below_barrier` | 26 | 42 | 282 | 0.53 | 26 | 60 | 306 | 0.75 |

#### Scheduling with more ready priorities

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `scaling.1_priority` | 119 | 119 | 165 | 1.49 | 118 | 118 | 163 | 1.48 |
| `scaling.2_priorities` | 119 | 119 | 166 | 1.49 | 118 | 118 | 263 | 1.48 |
| `scaling.8_priorities` | 119 | 119 | 166 | 1.49 | 118 | 118 | 263 | 1.48 |
| `scaling.28_priorities` | 119 | 119 | 166 | 1.49 | 118 | 118 | 263 | 1.48 |

#### Cost of a tick

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tick.0_waiting` | 39 | 39 | 64 | 0.49 | 64 | 64 | 103 | 0.80 |
| `tick.1_waiting` | 43 | 43 | 68 | 0.54 | 64 | 64 | 91 | 0.80 |
| `tick.8_waiting` | 43 | 43 | 68 | 0.54 | 64 | 64 | 94 | 0.80 |
| `tick.32_waiting` | 43 | 43 | 68 | 0.54 | 64 | 64 | 94 | 0.80 |

#### Periodic wake-ups: interval in cycles

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `time.delayuntil` | 79945 | 79999 | 80035 | 999.99 | 79745 | 79999 | 80000 | 999.99 |
| `time.timer` | 79898 | 80000 | 80059 | 1000.00 | 79939 | 79999 | 80064 | 999.99 |

#### select()

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `select.send` | 336 | 351 | 450 | 4.39 | 293 | 296 | 406 | 3.70 |
| `select.2_first` | 685 | 685 | 796 | 8.56 | 336 | 336 | 446 | 4.20 |
| `select.2_last` | 696 | 696 | 801 | 8.70 | 343 | 343 | 449 | 4.29 |
| `select.4_first` | 778 | 778 | 888 | 9.72 | 356 | 356 | 462 | 4.45 |
| `select.4_last` | 809 | 809 | 964 | 10.11 | 360 | 360 | 499 | 4.50 |
| `select.8_first` | 961 | 963 | 1101 | 12.04 | 356 | 356 | 499 | 4.45 |
| `select.8_last` | 1048 | 1050 | 1517 | 13.12 | 381 | 381 | 488 | 4.76 |
| `select.wake_2` | 1172 | 1173 | 1277 | 14.66 | 939 | 944 | 1049 | 11.80 |
| `select.wake_8` | 1262 | 1263 | 1361 | 15.79 | 978 | 982 | 1088 | 12.28 |
| `select.cycle_2` | 1933 | 1935 | 2057 | 24.19 | 1867 | 1873 | 2007 | 23.41 |
| `select.cycle_8` | 2330 | 2332 | 2437 | 29.15 | 1906 | 1912 | 2044 | 23.90 |
| `select.8_stale` | 2190 | 2193 | 2298 | 27.41 | — | — | — | — |
| `select.2_shared` | 538 | 538 | 645 | 6.72 | — | — | — | — |

#### Locks with a waiting task

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `contention.lock_substitute` | 174 | 178 | 272 | 2.23 | 1038 | 1040 | 1185 | 13.00 |
| `contention.lock_handoff` | 193 | 193 | 287 | 2.41 | 625 | 625 | 723 | 7.81 |
| `contention.lock_inversion` | 1019 | 1023 | 1159 | 12.79 | 2406 | 2408 | 2554 | 30.10 |
| `contention.mutexslim_block` | 380 | 380 | 477 | 4.75 | 859 | 860 | 1001 | 10.75 |
| `contention.mutexslim_handoff` | 335 | 335 | 340 | 4.19 | 440 | 440 | 574 | 5.50 |
| `contention.mutexslim_inversion` | 4899 | 4902 | 5159 | 61.27 | 5778 | 6111 | 6263 | 76.39 |

#### The heap: new and delete

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `heap.new_delete` | 128 | 128 | 229 | 1.60 | 346 | 347 | 487 | 4.34 |
| `heap.new_16` | 106 | 106 | 211 | 1.32 | 189 | 189 | 329 | 2.36 |
| `heap.delete_16` | 49 | 49 | 152 | 0.61 | 165 | 165 | 293 | 2.06 |
| `heap.new_128` | 106 | 106 | 212 | 1.32 | 189 | 189 | 352 | 2.36 |
| `heap.delete_128` | 49 | 49 | 151 | 0.61 | 165 | 165 | 297 | 2.06 |
| `heap.new_1024` | 106 | 106 | 211 | 1.32 | 189 | 189 | 341 | 2.36 |
| `heap.delete_1024` | 49 | 49 | 49 | 0.61 | 165 | 165 | 306 | 2.06 |
| `heap.new_holes` | 367 | 367 | 492 | 4.59 | 523 | 524 | 653 | 6.55 |

#### Primitives and data transfer, without contention

Cycles (microPlasma 80 MHz / FreeRTOS 80 MHz)

| Measurement | min | mean | max | mean µs | min | mean | max | mean µs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `semaphore.release_wait` | 117 | 117 | 219 | 1.46 | 208 | 208 | 316 | 2.60 |
| `lock.lock_unlock` | 62 | 62 | 133 | 0.78 | — | — | — | — |
| `mutex.retain_release` | 62 | 62 | 135 | 0.78 | 251 | 251 | 393 | 3.14 |
| `mutexslim.retain_release` | 68 | 68 | 141 | 0.85 | 322 | 322 | 426 | 4.03 |
| `rdwrlock.reader` | 82 | 82 | 154 | 1.02 | — | — | — | — |
| `rdwrlock.writer` | 129 | 129 | 203 | 1.61 | — | — | — | — |
| `flags.set_wait_reset` | 128 | 128 | 200 | 1.60 | 342 | 342 | 443 | 4.28 |
| `event.set_wait` | 85 | 85 | 132 | 1.06 | — | — | — | — |
| `integral.increment` | 93 | 93 | 165 | 1.16 | — | — | — | — |
| `countdown.decrement` | 58 | 58 | 130 | 0.72 | — | — | — | — |
| `signal.self_await` | 61 | 61 | 133 | 0.76 | 207 | 207 | 308 | 2.59 |
| `notify.self_clear` | 45 | 45 | 118 | 0.56 | 195 | 195 | 296 | 2.44 |
| `queue.u32_send_receive` | 189 | 189 | 291 | 2.36 | 295 | 295 | 415 | 3.69 |
| `queue.64b_send_receive` | 266 | 266 | 364 | 3.33 | 404 | 405 | 552 | 5.06 |
| `queue.string_move` | 402 | 403 | 591 | 5.04 | — | — | — | — |
| `mailbox.send_receive` | 112 | 112 | 211 | 1.40 | 308 | 308 | 464 | 3.85 |
| `stack.push_pop` | 123 | 123 | 195 | 1.54 | — | — | — | — |
| `dynqueue.send_receive` | 197 | 210 | 482 | 2.62 | — | — | — | — |
| `list.add_remove` | 151 | 151 | 249 | 1.89 | — | — | — | — |
| `mempool.malloc_free` | 194 | 194 | 292 | 2.42 | — | — | — | — |

</details>
